#pragma once
#include <BulletDynamics/Dynamics/btRigidBody.h>
#include <engine_types/physics/rigid_body/rigid_body_impulse.h>
#include <foundation/result/result.h>
#include <sub_system/physics/errors/physics_errors.h>

namespace enishi::physics::bullet3 {
    [[nodiscard]] bool is_finite_impulse(const types::RigidBodyImpulse& impulse);
    [[nodiscard]] foundation::Result<void, sub_system::PhysicsError> apply_world_impulse(
        btRigidBody& native_body, const types::RigidBodyImpulse& impulse);
} // namespace enishi::physics::bullet3
