#include "physics_world_impulse.h"
#include "rigid_body/rigid_body_impulse.h"
#include <cmath>
#include <debug/log/logger.h>
#include <format>

namespace enishi::physics::bullet3 {
    bool is_finite_impulse(const types::RigidBodyImpulse& impulse) {
        const auto finite = [](glm::vec3 value) {
            return std::isfinite(value.x) && std::isfinite(value.y) && std::isfinite(value.z);
        };
        return finite(impulse.world_velocity) && finite(impulse.world_torque) &&
               finite(impulse.local_velocity) && finite(impulse.local_torque) &&
               (!impulse.world_position.has_value() || finite(*impulse.world_position));
    }

    foundation::Result<void, sub_system::PhysicsError> apply_world_impulse(
        btRigidBody& native_body, const types::RigidBodyImpulse& impulse) {
        if (impulse.world_position.has_value()) {
            if (!native_body.isInWorld() || native_body.isStaticOrKinematicObject()) {
                return foundation::Error(sub_system::PhysicsError::MakeError,
                    "Click impulse rejected: body is disabled, static or kinematic");
            }
            const auto velocity = native_body.getLinearVelocity();
            const auto angular_velocity = native_body.getAngularVelocity();
            apply_rigid_body_impulse(native_body, impulse);
            const auto delta_velocity = native_body.getLinearVelocity() - velocity;
            const auto delta_angular_velocity = native_body.getAngularVelocity() - angular_velocity;
            debug::Logger::info(
                std::format("Bullet click impulse applied: delta velocity=({}, {}, {}), delta "
                            "angular velocity=({}, {}, {})",
                    delta_velocity.x(),
                    delta_velocity.y(),
                    delta_velocity.z(),
                    delta_angular_velocity.x(),
                    delta_angular_velocity.y(),
                    delta_angular_velocity.z()));
        } else if (native_body.isInWorld()) {
            apply_rigid_body_impulse(native_body, impulse);
        }
        return {};
    }
} // namespace enishi::physics::bullet3
