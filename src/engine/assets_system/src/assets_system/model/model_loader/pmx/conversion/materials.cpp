#include "materials.h"
#include "values.h"
#include <algorithm>
#include <engine_types/renderer/texture/model_texture.h>
#include <engine_types/renderer/uniform_buffer/material.h>
#include <format>
#include <string>
#include <utility>

namespace enishi::assets_system::pmx {
    namespace {
        constexpr std::uint8_t MATERIAL_FLAG_DRAW_BOTH_SIDES{0x01};
        constexpr std::uint8_t MATERIAL_FLAG_GROUND_SHADOW{0x02};
        constexpr std::uint8_t MATERIAL_FLAG_CAST_SHADOW{0x04};
        constexpr std::uint8_t MATERIAL_FLAG_RECEIVE_SHADOW{0x08};
        constexpr std::uint8_t MATERIAL_FLAG_DRAW_EDGE{0x10};
        constexpr std::uint8_t MATERIAL_FLAG_VERTEX_COLOR{0x20};
        constexpr std::uint8_t MATERIAL_FLAG_POINT_TOPOLOGY{0x40};
        constexpr std::uint8_t MATERIAL_FLAG_LINE_TOPOLOGY{0x80};
    } // namespace

    void make_materials(types::ModelData& model, const PMXData& data) {
        const auto texture_path = [&](std::string text) {
            std::replace(text.begin(), text.end(), '\\', '/');
            const std::u8string utf8(text.begin(), text.end());
            return (model.path.parent_path() / std::filesystem::path(utf8)).lexically_normal();
        };
        std::uint32_t first{};
        for (const auto& src : data.materials) {
            types::Material dst{};
            dst.name = types::UniformMaterial::UNIFORM_NAME;
            dst.display_name = src.name;
            dst.first_offset = first;
            dst.count = static_cast<std::uint32_t>(src.index_count);
            dst.instance_count = 1;
            first += dst.count;
            dst.double_sided = (src.flags & MATERIAL_FLAG_DRAW_BOTH_SIDES) != 0;
            dst.cast_ground_shadow = (src.flags & MATERIAL_FLAG_GROUND_SHADOW) != 0;
            dst.cast_shadow = (src.flags & MATERIAL_FLAG_CAST_SHADOW) != 0;
            dst.receive_shadow = (src.flags & MATERIAL_FLAG_RECEIVE_SHADOW) != 0;
            dst.outline_color = vector(src.edge_color);
            dst.outline_width = (src.flags & MATERIAL_FLAG_DRAW_EDGE) != 0 ? src.edge_size : 0;
            dst.vertex_color = (src.flags & MATERIAL_FLAG_VERTEX_COLOR) != 0;
            if ((src.flags & MATERIAL_FLAG_POINT_TOPOLOGY) != 0) {
                dst.topology = types::MaterialTopology::Points;
            } else if ((src.flags & MATERIAL_FLAG_LINE_TOPOLOGY) != 0) {
                dst.topology = types::MaterialTopology::Lines;
            } else {
                dst.topology = types::MaterialTopology::Triangles;
            }
            dst.variants = {types::Diffuse{vector(src.diffuse)},
                types::Specular{vector(src.specular), src.shininess},
                types::Ambient{vector(src.ambient)},
                glm::vec1(src.sphere_mode == PMXSphereMode::Multiply ? 1.0f : 0.0f),
                glm::vec1(src.sphere_mode == PMXSphereMode::Add ? 1.0f : 0.0f),
                glm::vec1((src.flags & MATERIAL_FLAG_DRAW_EDGE) != 0 ? 1.0f : 0.0f)};
            if (src.texture > NO_PMX_INDEX) {
                dst.textures.push_back({texture_path(data.textures[src.texture]),
                    types::ModelTexture::MODEL_TEXTURE_NAME,
                    types::ModelTexture::MODEL_SAMPLER_NAME});
            }
            if (src.sphere_texture > NO_PMX_INDEX && src.sphere_mode != PMXSphereMode::Disabled) {
                types::MaterialTexture texture{texture_path(data.textures[src.sphere_texture]),
                    types::ModelTexture::SPHERE_TEXTURE_NAME,
                    types::ModelTexture::SPHERE_SAMPLER_NAME};
                texture.blend = src.sphere_mode == PMXSphereMode::Add
                                    ? types::MaterialTexture::Blend::Add
                                    : types::MaterialTexture::Blend::Multiply;
                texture.coordinates = src.sphere_mode == PMXSphereMode::SubTexture
                                          ? types::MaterialTexture::Coordinates::UV
                                          : types::MaterialTexture::Coordinates::NormalProjection;
                texture.uv_channel = src.sphere_mode == PMXSphereMode::SubTexture ? 1 : 0;
                dst.textures.push_back(std::move(texture));
            }
            if (src.toon_texture > NO_PMX_INDEX) {
                const auto name = src.shared_toon != 0
                                      ? std::format("toon{:02}.bmp", src.toon_texture + 1)
                                      : data.textures[src.toon_texture];
                dst.textures.push_back({texture_path(name),
                    types::ModelTexture::TOON_TEXTURE_NAME,
                    types::ModelTexture::TOON_SAMPLER_NAME});
            }
            model.materials.push_back(std::move(dst));
        }
    }

    foundation::Result<void, AssetError> load_textures(
        types::ModelData& model, IAssetLoader* texture_loader) {
        for (const auto& material : model.materials) {
            for (const auto& texture : material.textures) {
                if (model.textures.contains(texture.path)) {
                    continue;
                }
                if (texture_loader == nullptr) {
                    return foundation::Error(
                        AssetError::MissingDependency, "PMX requires a texture loader");
                }
                auto loaded = texture_loader->load(texture.path);
                if (loaded.is_err()) {
                    return std::move(loaded).take_err().add_message(
                        "PMX material texture could not be loaded");
                }
                const auto value = std::get_if<types::AssetTextureData>(&loaded.unwrap());
                if (value == nullptr || *value == nullptr) {
                    return foundation::Error(
                        AssetError::InvalidAssetData, "PMX texture loader returned invalid data");
                }
                model.textures.emplace(texture.path, *value);
            }
        }
        return {};
    }
} // namespace enishi::assets_system::pmx
