#include "physics.h"
#include "values.h"
#include <array>
#include <utility>

namespace enishi::assets_system::pmx {
    namespace {
        constexpr std::uint8_t SOFT_BODY_FLAG_BENDING{1};
        constexpr std::uint8_t SOFT_BODY_FLAG_CLUSTER{2};
        constexpr std::uint8_t SOFT_BODY_FLAG_RANDOMIZE{4};
    } // namespace

    void make_physics(types::ModelData& model, const PMXData& data) {
        types::AddonRigidBodies bodies;
        for (const auto& src : data.rigid_bodies) {
            types::PhysicsRigidBody dst{};
            dst.name = src.name;
            dst.relate_bone_index = static_cast<std::uint32_t>(src.bone);
            dst.group_index = src.group;
            // The stored bits enable collision groups despite the field's name.
            dst.group_mask = src.non_collision_mask;
            if (src.mode == PMXRigidBodyMode::Kinematic) {
                dst.kind = types::RigidBodyKind::Kinematic;
            } else if (src.mode == PMXRigidBodyMode::Dynamic) {
                dst.kind = types::RigidBodyKind::Dynamic;
            } else {
                dst.kind = types::RigidBodyKind::DynamicAdjustBone;
            }
            if (src.shape == PMXRigidBodyShape::Sphere) {
                dst.shape = types::RBShapeSphere{src.size[0]};
            } else if (src.shape == PMXRigidBodyShape::Box) {
                dst.shape = types::RBShapeBox{src.size[0], src.size[1], src.size[2]};
            } else {
                dst.shape = types::RBShapeCapsule{src.size[0], src.size[1]};
            }
            dst.position = vector(src.position);
            if (src.bone > NO_PMX_INDEX) {
                dst.position -= vector(data.bones[src.bone].position);
            }
            dst.rotation = vector(src.rotation);
            dst.mass = src.mode == PMXRigidBodyMode::Kinematic ? 0 : src.mass;
            dst.linear_damping = src.linear_damping;
            dst.angular_damping = src.angular_damping;
            dst.restitution = src.restitution;
            dst.friction = src.friction;
            bodies.push_back(dst);
        }
        types::AddonPhysicsJoints joints;
        constexpr std::array kinds{types::JointKind::SpringSixDof,
            types::JointKind::SixDof,
            types::JointKind::PointToPoint,
            types::JointKind::ConeTwist,
            types::JointKind::Slider,
            types::JointKind::Hinge};
        for (const auto& src : data.joints) {
            types::PhysicsJoint dst{};
            dst.name = src.name;
            dst.kind = kinds[static_cast<std::size_t>(src.type)];
            dst.rigid_body_a = static_cast<std::uint32_t>(src.body_a);
            dst.rigid_body_b = static_cast<std::uint32_t>(src.body_b);
            dst.position = vector(src.position);
            dst.rotation = vector(src.rotation);
            if (src.type == PMXJointType::SpringSixDof || src.type == PMXJointType::SixDof) {
                dst.constrain_position_min = vector(src.translation_min);
                dst.constrain_position_max = vector(src.translation_max);
                dst.constrain_rotation_min = vector(src.rotation_min);
                dst.constrain_rotation_max = vector(src.rotation_max);
            }
            if (src.type == PMXJointType::SpringSixDof) {
                dst.spring_position = vector(src.translation_spring);
                dst.spring_rotation = vector(src.rotation_spring);
            }
            if (src.type == PMXJointType::ConeTwist || src.type == PMXJointType::Hinge) {
                dst.softness = src.translation_spring[0];
                dst.bias = src.translation_spring[1];
                dst.relaxation = src.translation_spring[2];
            }
            if (src.type == PMXJointType::ConeTwist) {
                dst.angular_span = vector(src.rotation_min);
                dst.damping = src.translation_min[0];
                dst.fix_threshold = src.translation_max[0];
                dst.angular_motor = {src.translation_min[2] != 0, 0, src.translation_max[2]};
                dst.motor_target_rotation = vector(src.rotation_spring);
            }
            if (src.type == PMXJointType::Slider) {
                dst.constrain_position_min.x = src.translation_min[0];
                dst.constrain_position_max.x = src.translation_max[0];
                dst.linear_motor = {src.translation_spring[0] != 0,
                    src.translation_spring[1],
                    src.translation_spring[2]};
            }
            if (src.type == PMXJointType::Slider || src.type == PMXJointType::Hinge) {
                dst.constrain_rotation_min.x = src.rotation_min[0];
                dst.constrain_rotation_max.x = src.rotation_max[0];
                dst.angular_motor = {
                    src.rotation_spring[0] != 0, src.rotation_spring[1], src.rotation_spring[2]};
            }
            joints.push_back(dst);
        }
        model.addons.emplace_back(std::move(bodies));
        model.addons.emplace_back(std::move(joints));
    }

    void make_soft_bodies(types::ModelData& model, const PMXData& data) {
        types::AddonSoftBodies bodies;
        constexpr std::array aero_models{types::AerodynamicModel::Point,
            types::AerodynamicModel::VertexTwoSided,
            types::AerodynamicModel::VertexOneSided,
            types::AerodynamicModel::FaceTwoSided,
            types::AerodynamicModel::FaceOneSided};
        for (const auto& src : data.soft_bodies) {
            types::SoftBody dst;
            dst.name = src.name;
            dst.shape = src.shape == PMXSoftBodyShape::TriangleMesh
                            ? types::SoftBodyShape::TriangleMesh
                            : types::SoftBodyShape::Rope;
            dst.material = static_cast<std::uint32_t>(src.material);
            dst.group_index = src.group;
            dst.collision_mask = static_cast<std::uint16_t>(~src.non_collision_mask);
            dst.generate_bending_constraints = (src.flags & SOFT_BODY_FLAG_BENDING) != 0;
            dst.generate_clusters = (src.flags & SOFT_BODY_FLAG_CLUSTER) != 0;
            dst.randomize_constraints = (src.flags & SOFT_BODY_FLAG_RANDOMIZE) != 0;
            dst.bending_distance = src.link_distance;
            dst.cluster_count = src.cluster_count;
            dst.mass = src.mass;
            dst.collision_margin = src.margin;
            dst.aerodynamic_model = aero_models[static_cast<std::size_t>(src.aero_model)];
            dst.settings = {src.config[0],
                src.config[1],
                src.config[2],
                src.config[3],
                src.config[4],
                src.config[5],
                src.config[6],
                src.config[7],
                src.config[8],
                src.config[9],
                src.config[10],
                src.config[11],
                src.cluster[0],
                src.cluster[1],
                src.cluster[2],
                src.cluster[3],
                src.cluster[4],
                src.cluster[5],
                src.iterations[0],
                src.iterations[1],
                src.iterations[2],
                src.iterations[3],
                src.stiffness[0],
                src.stiffness[1],
                src.stiffness[2]};
            for (const auto& anchor : src.anchors) {
                dst.anchors.push_back({static_cast<std::uint32_t>(anchor.body),
                    static_cast<std::uint32_t>(anchor.vertex)});
            }
            for (const auto vertex : src.pinned_vertices) {
                dst.pinned_vertices.push_back(static_cast<std::uint32_t>(vertex));
            }
            bodies.bodies.push_back(std::move(dst));
        }
        model.addons.emplace_back(std::move(bodies));
    }
} // namespace enishi::assets_system::pmx
