#include "model_event_impulse.h"

namespace enishi::core {
    foundation::Result<bool, ModelEventError> apply_model_impulse(
        sub_system::IPhysicsWorld& physics,
        const component::PhysicsBodiesComponent& state,
        types::BoneIndex bone,
        const types::RigidBodyImpulse& impulse,
        types::ModelClickSettings* click) {
        bool applied = false;
        bool kinematic = false;
        bool zero_mass = false;
        for (std::size_t index = 0; index < state.rigid_bodies.size(); ++index) {
            const auto& body = state.rigid_bodies[index];
            if (body.relate_bone_index != bone ||
                (click != nullptr && !click->accepts_push(body.kind))) {
                continue;
            }
            if (body.kind == types::RigidBodyKind::Kinematic) {
                kinematic = true;
                continue;
            }
            if (!(body.mass > 0.0f)) {
                zero_mass = true;
                continue;
            }
            if (!(index < state.handles.size())) {
                return foundation::Error(
                    ModelEventError::PhysicsFailed, "Clicked rigid body has no runtime handle");
            }
            const auto result = physics.apply_impulse(state.handles[index], impulse);
            if (result.is_err()) {
                return result.propagation(ModelEventError::PhysicsFailed)
                    .add_message("Cannot apply impulse to clicked bone");
            }
            applied = true;
        }
        if (click != nullptr) {
            click->last_result = applied
                                     ? "Bullet impulse applied (velocity change recorded in log)"
                                     : "No matching body";
            if (kinematic) {
                click->last_result += "; Kinematic hit: animation-driven, no physical impulse";
            }
            if (zero_mass) {
                click->last_result += "; zero-mass body cannot move from an impulse";
            }
        }
        return applied;
    }
} // namespace enishi::core
