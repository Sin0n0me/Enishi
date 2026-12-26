#pragma once
#include "joint/interface_native_joint_accessor.h"
#include <btBulletDynamicsCommon.h>
#include <span>

namespace enishi::physics::bullet3 {
    void set_body_constraints(btDiscreteDynamicsWorld& world,
        const btRigidBody& body,
        std::span<const INativeJointAccessor::NativeJoint> joints,
        bool enabled);
} // namespace enishi::physics::bullet3
