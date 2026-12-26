#pragma once
#include "../pmx_data.h"
#include <assets_system/interface_asset_loader.h>
#include <engine_types/assets/model/model_data.h>

namespace enishi::assets_system::pmx {
    void make_materials(types::ModelData& model, const PMXData& data);
    [[nodiscard]] foundation::Result<void, AssetError> load_textures(
        types::ModelData& model, IAssetLoader* texture_loader);
} // namespace enishi::assets_system::pmx
