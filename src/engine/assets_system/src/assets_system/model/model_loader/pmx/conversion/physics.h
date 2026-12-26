#pragma once
#include "../pmx_data.h"
#include <engine_types/assets/model/model_data.h>

namespace enishi::assets_system::pmx {
    void make_physics(types::ModelData& model, const PMXData& data);
    void make_soft_bodies(types::ModelData& model, const PMXData& data);
} // namespace enishi::assets_system::pmx
