#include "pmx_to_model_data.h"
#include "conversion/materials.h"
#include "conversion/physics.h"
#include "conversion/values.h"
#include "pmx_model_loader.h"
#include "pmx_runtime_support.h"
#include <algorithm>
#include <cstdint>
#include <glm/gtc/matrix_transform.hpp>
#include <limits>
#include <ranges>
#include <string>

namespace enishi::assets_system {
    namespace {
        using pmx::NO_PMX_INDEX;
        using pmx::vector;

        constexpr std::uint16_t BONE_FLAG_INHERIT_ROTATION{0x0100};
        constexpr std::uint16_t BONE_FLAG_INHERIT_TRANSLATION{0x0200};
        constexpr std::uint16_t BONE_FLAG_LOCAL_TRANSFORM{0x0080};
        constexpr std::uint16_t BONE_FLAG_FIXED_AXIS{0x0400};
        constexpr std::uint16_t BONE_FLAG_LOCAL_COORDINATE{0x0800};
        constexpr std::uint16_t BONE_FLAG_AFTER_PHYSICS{0x1000};
        constexpr std::uint16_t BONE_FLAG_IK{0x0020};
        foundation::Result<void, AssetError> validate_rigid_body_support(const PMXData& data) {
            for (const auto& body : data.rigid_bodies) {
                if (body.bone == NO_PMX_INDEX) {
                    return foundation::Error(AssetError::UnsupportedFeature,
                        "PMX runtime does not support rigid bodies without a related bone");
                }
            }
            return {};
        }

        types::BoneIndex bone_index(std::int32_t index) {
            return index == NO_PMX_INDEX ? types::INVALID_BONE_INDEX
                                         : static_cast<types::BoneIndex>(index);
        }

        std::uint16_t legacy_skinning_index(std::int32_t index) {
            // The shader fetches both matrices, even when an influence has zero weight.
            // Runtime validation rejects missing bones with a nonzero weight.
            constexpr std::uint16_t first_bone = 0;
            return index == NO_PMX_INDEX ? first_bone : static_cast<std::uint16_t>(index);
        }

        void make_vertices(types::ModelData& model, const PMXData& data) {
            const bool wide_skinning =
                std::ranges::any_of(data.vertices, [](const PMXVertex& vertex) {
                    return vertex.deform_type == PMXDeformType::BDEF4 ||
                           vertex.deform_type == PMXDeformType::QDEF ||
                           std::ranges::any_of(vertex.bones, [](std::int32_t index) {
                               return index > std::numeric_limits<std::uint16_t>::max() - 1;
                           });
                });
            model.vertices.reserve(data.vertices.size());
            model.skinning_methods.reserve(data.vertices.size());
            model.additional_uv_channels.resize(data.additional_uv_count);
            const bool spherical = std::ranges::any_of(data.vertices,
                [](const auto& vertex) { return vertex.deform_type == PMXDeformType::SDEF; });
            if (spherical) {
                model.spherical_blends.reserve(data.vertices.size());
            }
            for (const auto& v : data.vertices) {
                types::VertexVariants vertex{
                    types::Vertex{vector(v.position), vector(v.normal), {v.uv[0], v.uv[1]}}};
                if (wide_skinning) {
                    auto weights = vector(v.weights);
                    if (v.deform_type == PMXDeformType::BDEF4 ||
                        v.deform_type == PMXDeformType::QDEF) {
                        weights /= weights.x + weights.y + weights.z + weights.w;
                    }
                    vertex.emplace_back(
                        types::Skinning4{{static_cast<std::uint32_t>(v.bones[0]),
                                             static_cast<std::uint32_t>(v.bones[1]),
                                             static_cast<std::uint32_t>(v.bones[2]),
                                             static_cast<std::uint32_t>(v.bones[3])},
                            weights});
                } else {
                    vertex.emplace_back(types::Skinning{
                        {legacy_skinning_index(v.bones[0]), legacy_skinning_index(v.bones[1])},
                        {v.weights[0], v.weights[1]}});
                }
                vertex.emplace_back(types::EdgeFlag{v.edge_scale});
                model.vertices.push_back(std::move(vertex));
                auto method = types::SkinningMethod::LinearBlend;
                if (v.deform_type == PMXDeformType::QDEF) {
                    method = types::SkinningMethod::DualQuaternion;
                } else if (v.deform_type == PMXDeformType::SDEF) {
                    method = types::SkinningMethod::SphericalBlend;
                }
                model.skinning_methods.push_back(method);
                if (spherical) {
                    types::SphericalBlend blend;
                    if (v.deform_type == PMXDeformType::SDEF) {
                        constexpr float correction_scale = 0.5f;
                        blend.center = vector(v.sdef_center);
                        const auto radius0 = vector(v.sdef_radius0);
                        const auto radius1 = vector(v.sdef_radius1);
                        const auto weighted = radius0 * v.weights[0] + radius1 * v.weights[1];
                        blend.anchor0 = blend.center + (radius0 - weighted) * correction_scale;
                        blend.anchor1 = blend.center + (radius1 - weighted) * correction_scale;
                    }
                    model.spherical_blends.push_back(blend);
                }
                for (std::size_t channel = 0; channel < v.additional_uvs.size(); ++channel) {
                    model.additional_uv_channels[channel].push_back(
                        vector(v.additional_uvs[channel]));
                }
            }
            model.indices = data.indices;
        }

        void make_bones(types::ModelData& model, const PMXData& data) {
            types::AddonBones bones(data.bones.size());
            types::AddonIKs iks;
            types::AddonBoneConstraints constraints;
            for (std::size_t i = 0; i < data.bones.size(); ++i) {
                const auto& src = data.bones[i];
                auto& dst = bones[i];
                dst.name = src.name;
                dst.bone_node.parent = bone_index(src.parent);
                const auto position = vector(src.position);
                const auto parent_position =
                    src.parent < 0 ? glm::vec3(0) : vector(data.bones[src.parent].position);
                dst.bind_bone.local = glm::translate(glm::mat4(1), position - parent_position);
                dst.bind_bone.global = glm::translate(glm::mat4(1), position);
                dst.bind_bone.global_inverse = glm::translate(glm::mat4(1), -position);
                if (src.parent > NO_PMX_INDEX) {
                    bones[src.parent].bone_node.children.push_back(i);
                }
                types::BoneConstraint constraint;
                constraint.bone = i;
                constraint.source = bone_index(src.inherit_parent);
                constraint.rotation_weight =
                    (src.flags & BONE_FLAG_INHERIT_ROTATION) != 0 ? src.inherit_weight : 0;
                constraint.translation_weight =
                    (src.flags & BONE_FLAG_INHERIT_TRANSLATION) != 0 ? src.inherit_weight : 0;
                constraint.local_space = (src.flags & BONE_FLAG_LOCAL_TRANSFORM) != 0;
                constraint.after_physics = (src.flags & BONE_FLAG_AFTER_PHYSICS) != 0;
                constraint.evaluation_order = src.layer;
                constexpr std::uint16_t BONE_FLAG_EXTERNAL_PARENT = 0x2000;
                if ((src.flags & BONE_FLAG_EXTERNAL_PARENT) != 0) {
                    constraint.external_transform_slot = src.external_parent;
                }
                if ((src.flags & BONE_FLAG_FIXED_AXIS) != 0) {
                    constraint.rotation_axis = vector(src.fixed_axis);
                }
                if ((src.flags & BONE_FLAG_LOCAL_COORDINATE) != 0) {
                    const auto x = vector(src.local_x);
                    const auto z = vector(src.local_z);
                    const auto y = glm::cross(z, x);
                    // Manipulation axes are metadata, not a restriction on motion rotations.
                    constraint.local_axes = glm::mat3(x, y, glm::cross(x, y));
                }
                constraints.constraints.push_back(constraint);
                if ((src.flags & BONE_FLAG_IK) != 0) {
                    types::CCDIK ik{};
                    ik.iterations = static_cast<std::uint32_t>(src.ik_iterations);
                    ik.target = bone_index(src.ik_target);
                    ik.ik_bone = i;
                    ik.limit = types::IKLimitAngle{src.ik_angle};
                    for (const auto& link : src.ik_links) {
                        ik.chain.push_back(bone_index(link.bone));
                        ik.link_limits.push_back(
                            {link.limited != 0, vector(link.lower), vector(link.upper)});
                    }
                    iks.push_back(types::IK{std::move(ik)});
                }
            }
            model.addons.emplace_back(std::move(bones));
            model.addons.emplace_back(std::move(iks));
            model.addons.emplace_back(std::move(constraints));
        }

        void make_morphs(types::ModelData& model, const PMXData& data) {
            types::AddonMorphTargets targets;
            // Preserve the existing vertex-morph representation and source morph indices.
            types::AddonMorphs vertices;
            for (std::size_t i = 0; i < data.vertices.size(); ++i) {
                vertices.base_vertices.push_back({i, vector(data.vertices[i].position)});
            }
            vertices.vertices.resize(data.morphs.size());
            for (std::size_t i = 0; i < data.morphs.size(); ++i) {
                const auto& src = data.morphs[i];
                types::MorphTarget target;
                target.name = src.name;
                target.weight_mode = src.type == PMXMorphType::Flip
                                         ? types::MorphWeightMode::DiscreteSelection
                                         : types::MorphWeightMode::Continuous;
                for (const auto& o : src.offsets) {
                    const auto index = static_cast<std::uint32_t>(o.index);
                    switch (src.type) {
                        case PMXMorphType::Group:
                        case PMXMorphType::Flip:
                            target.offsets.emplace_back(types::MorphWeightOffset{index, o.weight});
                            break;
                        case PMXMorphType::Vertex:
                            target.offsets.emplace_back(
                                types::VertexMorphOffset{index, vector(o.translation)});
                            vertices.vertices[i].push_back({index, vector(o.translation)});
                            break;
                        case PMXMorphType::Bone:
                            target.offsets.emplace_back(types::BoneMorphOffset{index,
                                vector(o.translation),
                                glm::quat(
                                    o.rotation[3], o.rotation[0], o.rotation[1], o.rotation[2])});
                            break;
                        case PMXMorphType::Material: {
                            types::MaterialMorphOffset material{index,
                                o.operation == 0 ? types::MorphOperation::Multiply
                                                 : types::MorphOperation::Add,
                                {}};
                            material.properties = {
                                {"diffuse", vector(o.diffuse)},
                                {"specular", glm::vec4(vector(o.specular), 0)},
                                {"shininess", glm::vec4(o.shininess, 0, 0, 0)},
                                {"ambient", glm::vec4(vector(o.ambient), 0)},
                                {"outline_color", vector(o.edge_color)},
                                {"outline_width", glm::vec4(o.edge_size, 0, 0, 0)},
                                {"base_color_texture_tint", vector(o.texture)},
                                {"environment_texture_tint", vector(o.sphere)},
                                {"shading_ramp_texture_tint", vector(o.toon)},
                            };
                            target.offsets.emplace_back(std::move(material));
                            break;
                        }
                        case PMXMorphType::Impulse:
                            target.offsets.emplace_back(types::ImpulseMorphOffset{index,
                                o.operation != 0,
                                vector(o.translation),
                                vector(o.torque),
                                o.translation == PMXVec3{} && o.torque == PMXVec3{}});
                            break;
                        default:
                            target.offsets.emplace_back(types::UVMorphOffset{index,
                                static_cast<std::uint32_t>(src.type) -
                                    static_cast<std::uint32_t>(PMXMorphType::UV),
                                vector(o.uv)});
                            break;
                    }
                }
                targets.targets.push_back(std::move(target));
            }
            model.addons.emplace_back(std::move(vertices));
            model.addons.emplace_back(std::move(targets));
        }
    } // namespace

    foundation::Result<types::AssetModelData, AssetError> PMXToModelData::to_model_data(
        const std::filesystem::path& path, const PMXData& data, IAssetLoader* texture_loader) {
        auto valid = PMXModelLoader::validate(data);
        if (valid.is_err()) {
            return std::move(valid).take_err();
        }
        auto supported = validate_rigid_body_support(data);
        if (supported.is_err()) {
            return std::move(supported).take_err();
        }
        supported = validate_pmx_runtime_support(data);
        if (supported.is_err()) {
            return std::move(supported).take_err();
        }
        auto model = std::make_shared<types::ModelData>();
        model->name = data.name;
        model->path = path;
        make_vertices(*model, data);
        make_bones(*model, data);
        make_morphs(*model, data);
        pmx::make_materials(*model, data);
        pmx::make_physics(*model, data);
        pmx::make_soft_bodies(*model, data);
        auto textures = pmx::load_textures(*model, texture_loader);
        if (textures.is_err()) {
            return std::move(textures).take_err();
        }
        return model;
    }
} // namespace enishi::assets_system
