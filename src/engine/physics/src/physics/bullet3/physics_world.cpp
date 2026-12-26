#include "physics_world.h"
#include "filter/filter_callback.h"
#include "joint/joint.h"
#include "motion_state/default/model_default_motion_state.h"
#include "physics_native_resource_maker.h"
#include "physics_world_impulse.h"
#include "physics_world_visibility.h"
#include "rigid_body/rigid_body.h"
#include <physics/common/physics_bone_views.h>

namespace enishi::physics::bullet3 {
    constexpr float GRAVITY = 9.80665f;

    PhysicsWorld::PhysicsWorld(std::shared_ptr<sub_system::IPhysicsWorldConfigWriter> config)
        : resource_pool(std::make_shared<PhysicsResourcePool>())
        , object_manager(std::make_unique<PhysicsObjectManager>())
        , handle_mapper(std::make_unique<PhysicsHandleMapper>())
        , broadphase(std::make_unique<btDbvtBroadphase>())
        , collision_config(std::make_unique<btDefaultCollisionConfiguration>())
        , solver(std::make_unique<btSequentialImpulseConstraintSolver>())
        , config(config) {
        // BulletのWorldの作成
        this->dispatcher = std::make_unique<btCollisionDispatcher>(this->collision_config.get());
        this->world = std::make_unique<btDiscreteDynamicsWorld>(this->dispatcher.get(),
            this->broadphase.get(),
            this->solver.get(),
            this->collision_config.get());
    }

    PhysicsWorld::~PhysicsWorld(void) {
        // Bullet borrows the pooled objects; detach them before their owners are destroyed.
        while (this->world->getNumConstraints() > 0) {
            this->world->removeConstraint(
                this->world->getConstraint(this->world->getNumConstraints() - 1));
        }
        while (this->world->getNumCollisionObjects() > 0) {
            this->world->removeCollisionObject(
                this->world->getCollisionObjectArray()[this->world->getNumCollisionObjects() - 1]);
        }
    }

    foundation::Option<types::PhysicsHandle> PhysicsWorld::resolve_object(
        const types::PhysicsHandle& handle) const noexcept {
        const auto mapped = this->handle_mapper->get(handle);
        if (handle.type != types::PhysicsHandleType::PhysicsObject || mapped.is_none()) {
            return {};
        }
        return types::PhysicsHandle(
            mapped.unwrap().resource, types::PhysicsHandleType::PhysicsObject);
    }

    foundation::VoidResult<sub_system::PhysicsError> enishi::physics::bullet3::PhysicsWorld::init(
        void) {
        auto& info = this->world->getSolverInfo();
        info.m_numIterations = 10;
        info.m_solverMode = btSolverMode::SOLVER_SIMD;

        // 重力設定
        this->world->setGravity(btVector3(0, -GRAVITY * 2.0f, 0));

        // 地面作成
        auto motion_state_view = this->resource_pool->get_native_motion_state_accessor();
        auto ground_motion_state =
            std::make_shared<ModelDefaultMotionState>(btTransform::getIdentity());
        auto [motion_state_index, motion_state] =
            motion_state_view->emplace_native_motion_state(ground_motion_state);
        auto opt = motion_state_view->link_motion_state(
            motion_state_index, std::move(ground_motion_state));
        if (opt.is_none()) {
            return foundation::Error(
                sub_system::PhysicsError::MakeError, "Failed to link the ground motion state");
        }

        auto [shape_index, shape] =
            this->resource_pool->get_native_shape_accessor()->emplace_native_shape(
                std::make_unique<btStaticPlaneShape>(btVector3(0, 1, 0), 0.0f));

        auto [rigid_body_index, rigid_body] =
            this->resource_pool->get_native_rigid_body_accessor()->emplace_native_rigid_body(
                std::make_unique<btRigidBody>(btRigidBody::btRigidBodyConstructionInfo{
                    0,
                    motion_state.get(),
                    shape.get(),
                    btVector3(0, 0, 0),
                }));
        world->addRigidBody(rigid_body.get());

        {
            auto filter_callback = std::make_unique<FilterCallback>();
            filter_callback->add_proxy(rigid_body->getBroadphaseProxy());
            this->filter_callback = std::move(filter_callback);
            world->getPairCache()->setOverlapFilterCallback(this->filter_callback.get());
        }

        return {};
    }

    void PhysicsWorld::simulation(const types::DeltaTime& dt) {
        if (!this->config->can_update()) {
            return;
        }

        const auto fixed_step_time = this->config->get_fixed_step_time();
        this->refresh_enabled_bodies();
        for (auto* body : this->enabled_bodies) {
            body->sync_animation();
        }
        // Kinematic bodies do not merge Bullet islands. Wake joint-only connections too,
        // including attachments whose authored bone is not a descendant of the moving anchor.
        for (int index = 0; index < this->world->getNumConstraints(); ++index) {
            auto* joint = this->world->getConstraint(index);
            if (!joint->isEnabled()) {
                continue;
            }
            auto& a = joint->getRigidBodyA();
            auto& b = joint->getRigidBodyB();
            if (a.isKinematicObject() && a.isActive() && !b.isActive()) {
                b.activate(true);
            }
            if (b.isKinematicObject() && b.isActive() && !a.isActive()) {
                a.activate(true);
            }
        }
        const auto max_step = this->config->get_max_step_count();

        // Bullet uses seconds: dt_seconds = dt_microseconds / UNITS_PER_SECOND.
        this->world->stepSimulation(static_cast<btScalar>(dt.to_float_second()),
            max_step,
            static_cast<btScalar>(fixed_step_time));
    }

    void PhysicsWorld::set_gravity(const glm::vec3& vec) {
        this->world->setGravity(btVector3(vec.x, vec.y, vec.z));
    }

    foundation::Result<types::PhysicsHandle, sub_system::PhysicsError> PhysicsWorld::add_object(
        void) noexcept {
        return this->handle_mapper->make(types::PhysicsHandleType::PhysicsObject,
            types::ResourceHandles{
                .resource = this->object_manager->add_object(),
            });
    }

    foundation::Result<types::PhysicsHandle, sub_system::PhysicsError> PhysicsWorld::add_rigid_body(
        const types::PhysicsHandle& object_handle,
        const types::PhysicsRigidBody& rigid_body_description,
        std::shared_ptr<sub_system::IPhysicsBoneViewList> view_list,
        std::shared_ptr<sub_system::IBoneUpdater> updater,
        std::shared_ptr<sub_system::IPhysicsBoneView> physics_bone_view) noexcept {
        const auto object = this->resolve_object(object_handle);
        if (object.is_none()) {
            return foundation::Error(
                sub_system::PhysicsError::MakeError, "Physics object is missing");
        }
        auto&& [active_motion_state, kinematic_motion_state] =
            PhysicsNativeResourceMaker::make_motion_state(rigid_body_description, true);
        const auto kinematic_motion_state_shared =
            std::shared_ptr<IMMDMotionState>(std::move(kinematic_motion_state));
        const auto active_motion_state_shared =
            std::shared_ptr<IMMDMotionState>(std::move(active_motion_state));
        auto&& result_shape = PhysicsNativeResourceMaker::make_shape(rigid_body_description);
        if (result_shape.is_err()) {
            return result_shape.propagation(sub_system::PhysicsError::MakeError);
        }
        auto&& shape = result_shape.unwrap_mut();

        auto&& rigid_body_result =
            PhysicsNativeResourceMaker::make_rigid_body(rigid_body_description,
                shape.get(),
                active_motion_state_shared.get(),
                kinematic_motion_state_shared.get());
        if (rigid_body_result.is_err()) {
            return rigid_body_result.propagation(sub_system::PhysicsError::MakeError);
        }
        const auto rigid_body_view = this->resource_pool->get_native_rigid_body_accessor();

        // モーションステートの作成
        const auto motion_accessor = this->resource_pool->get_native_motion_state_accessor();
        const auto [kinematic_motion_state_handle, kms] =
            motion_accessor->emplace_native_motion_state(kinematic_motion_state_shared);
        const auto [active_motion_state_handle, ams] =
            motion_accessor->emplace_native_motion_state(active_motion_state_shared);
        auto opt_kinematic_motion_state =
            motion_accessor->link_motion_state(kinematic_motion_state_handle,
                std::shared_ptr<sub_system::IMotionState>(kinematic_motion_state_shared));
        auto opt_active_motion_state =
            motion_accessor->link_motion_state(active_motion_state_handle,
                std::shared_ptr<sub_system::IMotionState>(active_motion_state_shared));
        if (opt_kinematic_motion_state.is_none() || opt_active_motion_state.is_none()) {
            return foundation::Error(
                sub_system::PhysicsError::MakeError, "Failed to link rigid body motion states");
        }

        // 形状の作成
        const auto [shape_handle, s] =
            this->resource_pool->get_native_shape_accessor()->emplace_native_shape(
                std::move(shape));

        // 剛体の作成
        const auto [rigid_body_handle, native_rigid_body] =
            rigid_body_view->emplace_native_rigid_body(std::move(rigid_body_result).unwrap_mut());
        auto opt_rigid_body = rigid_body_view->link_rigid_body(rigid_body_handle,
            std::make_unique<BulletRigidBody>(*native_rigid_body,
                *active_motion_state_shared,
                *kinematic_motion_state_shared,
                PhysicsBoneViews{
                    .views = view_list,
                    .updater = updater,
                    .physics_bone_view = physics_bone_view,
                },
                rigid_body_description.kind,
                rigid_body_description.relate_bone_index));
        if (opt_rigid_body.is_none()) {
            return foundation::Error(
                sub_system::PhysicsError::MakeError, "Failed to link the native rigid body");
        }
        auto& rigid_body = opt_rigid_body.unwrap_mut();
        rigid_body->set_active(true);
        rigid_body->reset_transform();

        const auto handle = this->handle_mapper->make(types::PhysicsHandleType::RigidBody,
            types::ResourceHandles{
                .resource = rigid_body_handle,
            });

        // Bulletの世界に追加
        const auto mask = rigid_body_description.group_mask;
        const auto group = 1 << rigid_body_description.group_index;
        this->world->addRigidBody(native_rigid_body.get(), group, mask);
        this->registered_bodies.push_back({native_rigid_body.get(), rigid_body.get()});
        this->enabled_bodies_dirty = true;

        // オブジェクトとリンク
        auto linked = this->object_manager->link_handle(object.unwrap(), handle);
        if (linked.is_err()) {
            return linked.propagation(sub_system::PhysicsError::MakeError);
        }

        return handle;
    }

    foundation::Result<types::PhysicsHandle, sub_system::PhysicsError> PhysicsWorld::add_joint(
        const types::PhysicsHandle& object_handle, const types::PhysicsJoint& joint) noexcept {
        const auto object = this->resolve_object(object_handle);
        if (object.is_none()) {
            return foundation::Error(
                sub_system::PhysicsError::MakeError, "Physics object is missing");
        }
        const auto opt_rigid_body_handles =
            this->object_manager->get_handles(object.unwrap(), types::PhysicsHandleType::RigidBody);
        if (opt_rigid_body_handles.is_none()) {
            return foundation::Error(sub_system::PhysicsError::MakeError,
                "Cannot create joint: rigid body handles are missing");
        }
        const auto rigid_body_handles = opt_rigid_body_handles.unwrap();
        const size_t size = rigid_body_handles.size();
        const size_t index_rigid_body_a = joint.rigid_body_a;
        const size_t index_rigid_body_b = joint.rigid_body_b;
        // 0 index
        if (index_rigid_body_a == index_rigid_body_b) {
            return foundation::Error(sub_system::PhysicsError::MakeError,
                "Cannot create a joint connecting a rigid body to itself");
        }
        if (size < (index_rigid_body_a + 1) || size < (index_rigid_body_b + 1)) {
            return foundation::Error(
                sub_system::PhysicsError::MakeError, "Joint rigid body index is out of range");
        }

        // Jointのインデックスに対応した剛体の取得
        const auto opt_mapped_rigid_body_a =
            this->handle_mapper->get(rigid_body_handles[index_rigid_body_a]);
        const auto opt_mapped_rigid_body_b =
            this->handle_mapper->get(rigid_body_handles[index_rigid_body_b]);
        if (opt_mapped_rigid_body_a.is_none() || opt_mapped_rigid_body_b.is_none()) {
            return foundation::Error(
                sub_system::PhysicsError::MakeError, "Joint rigid body handle mapping is missing");
        }
        const auto& mapped_rigid_body_a = opt_mapped_rigid_body_a.unwrap();
        const auto& mapped_rigid_body_b = opt_mapped_rigid_body_b.unwrap();

        const auto accessor = this->resource_pool->get_native_rigid_body_accessor();
        const auto opt_rigid_body_a = accessor->get_native_rigid_body(mapped_rigid_body_a.resource);
        const auto opt_rigid_body_b = accessor->get_native_rigid_body(mapped_rigid_body_b.resource);
        if (opt_rigid_body_a.is_none() || opt_rigid_body_b.is_none()) {
            return foundation::Error(
                sub_system::PhysicsError::MakeError, "Joint native rigid body is missing");
        }
        const auto& rigid_body_a = opt_rigid_body_a.unwrap();
        const auto& rigid_body_b = opt_rigid_body_b.unwrap();

        auto result_joint =
            PhysicsNativeResourceMaker::make_joint(joint, rigid_body_a.get(), rigid_body_b.get());
        if (result_joint.is_err()) {
            return result_joint.propagation(sub_system::PhysicsError::MakeError)
                .add_message("Failed to create the native joint");
        }
        auto& native_joint = result_joint.unwrap_mut();

        // Bulletの世界に追加
        this->world->addConstraint(native_joint.get());

        const auto [resource_handle, _] =
            this->resource_pool->get_native_joint_accessor()->emplace_native_joint(
                std::move(native_joint));

        const auto handle = this->handle_mapper->make(types::PhysicsHandleType::Joint,
            types::ResourceHandles{
                .resource = resource_handle,
            });

        // オブジェクトとリンク
        auto linked = this->object_manager->link_handle(object.unwrap(), handle);
        if (linked.is_err()) {
            return linked.propagation(sub_system::PhysicsError::MakeError);
        }

        return handle;
    }

    void PhysicsWorld::reset_physics(sub_system::IBoneUpdater* const updater) {
        const auto rigid_body_view = this->resource_pool->get_native_rigid_body_accessor();
        const auto rigid_bodies = rigid_body_view->get_rigid_bodies();
        const auto native_rigid_bodies = rigid_body_view->get_native_rigid_bodies();

        for (auto& rb : rigid_bodies) {
            rb->set_active(false);
            rb->reset_transform();
        }
        for (auto& rb : rigid_bodies) {
            rb->apply_global_transform();
        }
        for (auto& rb : rigid_bodies) {
            rb->apply_local_transform();
        }

        if (updater != nullptr) {
            updater->update_global_form_roots();
        }

        for (auto& rigid_body : native_rigid_bodies) {
            const auto cache = world->getPairCache();
            if (cache != nullptr && rigid_body->getBroadphaseHandle() != nullptr) {
                cache->cleanProxyFromPairs(
                    rigid_body->getBroadphaseHandle(), this->world->getDispatcher());
            }
        }
        for (auto& rb : rigid_bodies) {
            rb->reset();
        }
    }

    void PhysicsWorld::apply_physics(void) {
        if (!this->config->can_update()) {
            return;
        }
        this->refresh_enabled_bodies();
        for (auto* rb : this->enabled_bodies) {
            rb->apply_global_transform();
        }
        for (auto* rb : this->enabled_bodies) {
            rb->apply_local_transform();
        }
    }

    void PhysicsWorld::refresh_enabled_bodies() {
        if (!this->enabled_bodies_dirty) {
            return;
        }
        this->enabled_bodies.clear();
        this->enabled_bodies.reserve(this->registered_bodies.size());
        // Preserve registration order, including bodies sharing the same bone.
        for (const auto& entry : this->registered_bodies) {
            if (entry.native->isInWorld()) {
                this->enabled_bodies.push_back(entry.wrapper);
            }
        }
        this->enabled_bodies_dirty = false;
    }

    foundation::Result<void, sub_system::PhysicsError> PhysicsWorld::set_body_enabled(
        const types::PhysicsHandle& handle, const bool enabled) {
        const auto mapped = this->handle_mapper->get(handle);
        if (handle.type != types::PhysicsHandleType::RigidBody || mapped.is_none()) {
            return foundation::Error(sub_system::PhysicsError::MakeError,
                "Visibility target is not a registered rigid body");
        }
        const auto accessor = this->resource_pool->get_native_rigid_body_accessor();
        const auto body = accessor->get_native_rigid_body(mapped.unwrap().resource);
        const auto wrapper = accessor->get_rigid_body(mapped.unwrap().resource);
        if (body.is_none() || body.unwrap() == nullptr || wrapper.is_none()) {
            return foundation::Error(
                sub_system::PhysicsError::MakeError, "Visibility target body is missing");
        }
        auto* const native = body.unwrap().get();
        const auto disabled = this->disabled_body_filters.find(handle);
        if (enabled == (disabled == this->disabled_body_filters.end())) {
            return {};
        }
        const auto joints = this->resource_pool->get_native_joint_accessor()->get_native_joints();
        if (!enabled) {
            const auto* const proxy = native->getBroadphaseProxy();
            if (proxy == nullptr) {
                return foundation::Error(sub_system::PhysicsError::MakeError,
                    "Visibility target is outside the physics world");
            }
            this->disabled_body_filters.emplace(
                handle, std::pair{proxy->m_collisionFilterGroup, proxy->m_collisionFilterMask});
            // Detach constraints before either endpoint leaves the world.
            set_body_constraints(*this->world, *native, joints, false);
            this->world->removeRigidBody(native);
            this->enabled_bodies_dirty = true;
            return {};
        }

        // Animation can advance while hidden. Resume at its current pose without stale velocity.
        wrapper.unwrap()->reset_transform();
        wrapper.unwrap()->reset();
        this->world->addRigidBody(native, disabled->second.first, disabled->second.second);
        this->enabled_bodies_dirty = true;
        this->disabled_body_filters.erase(disabled);
        native->activate(true);
        set_body_constraints(*this->world, *native, joints, true);
        return {};
    }

    foundation::Result<void, sub_system::PhysicsError> PhysicsWorld::apply_impulse(
        const types::PhysicsHandle& handle, const types::RigidBodyImpulse& impulse) {
        if (!is_finite_impulse(impulse)) {
            return foundation::Error(
                sub_system::PhysicsError::MakeError, "Non-finite rigid body impulse");
        }
        const auto mapped = this->handle_mapper->get(handle);
        if (handle.type != types::PhysicsHandleType::RigidBody || mapped.is_none()) {
            return foundation::Error(sub_system::PhysicsError::MakeError,
                "Impulse target is not a registered rigid body");
        }
        const auto body =
            this->resource_pool->get_native_rigid_body_accessor()->get_native_rigid_body(
                mapped.unwrap().resource);
        if (body.is_none() || body.unwrap() == nullptr) {
            return foundation::Error(
                sub_system::PhysicsError::MakeError, "Impulse target body is missing");
        }
        return apply_world_impulse(*body.unwrap(), impulse);
    }

    sub_system::IPhysicsWorldConfigWriter* PhysicsWorld::get_config_writer(void) noexcept {
        return this->config.get();
    }

    const sub_system::IPhysicsWorldConfigReader* PhysicsWorld::get_config_reader(
        void) const noexcept {
        return this->config.get();
    }
} // namespace enishi::physics::bullet3
