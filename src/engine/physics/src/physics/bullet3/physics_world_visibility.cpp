#include "physics_world_visibility.h"

namespace enishi::physics::bullet3 {
    void set_body_constraints(btDiscreteDynamicsWorld& world,
        const btRigidBody& body,
        std::span<const INativeJointAccessor::NativeJoint> joints,
        bool enabled) {
        for (const auto& joint : joints) {
            const auto& first = joint->getRigidBodyA();
            const auto& second = joint->getRigidBodyB();
            if ((&first != &body && &second != &body) || !first.isInWorld() ||
                !second.isInWorld()) {
                continue;
            }
            if (enabled) {
                world.addConstraint(joint.get());
            } else {
                world.removeConstraint(joint.get());
            }
        }
    }
} // namespace enishi::physics::bullet3
