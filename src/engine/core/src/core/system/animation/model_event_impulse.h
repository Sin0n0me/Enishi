#pragma once
#include "model_event_error.h"
#include <component/physics_bodies_component.h>
#include <engine_types/assets/model/addons/bone.h>
#include <engine_types/input/model_click_settings.h>
#include <engine_types/physics/rigid_body/rigid_body_impulse.h>
#include <foundation/result/result.h>
#include <sub_system/physics/interface_physics_world.h>

namespace enishi::core {
    [[nodiscard]] foundation::Result<bool, ModelEventError> apply_model_impulse(
        sub_system::IPhysicsWorld& physics,
        const component::PhysicsBodiesComponent& state,
        types::BoneIndex bone,
        const types::RigidBodyImpulse& impulse,
        types::ModelClickSettings* click);
} // namespace enishi::core
