#include "pmx_validation.h"
#include <cmath>
#include <initializer_list>
#include <utility>

namespace enishi::assets_system::pmx {
    namespace {
        constexpr std::int32_t NO_PMX_INDEX{-1};
        constexpr float PMX_VERSION_2_0{2.0f};
        constexpr float PMX_VERSION_2_1{2.1f};
        constexpr std::uint8_t MAX_ADDITIONAL_UV_COUNT{4};
        constexpr std::size_t TRIANGLE_VERTEX_COUNT{3};
        constexpr std::uint8_t MAX_SHARED_TOON_MODE{1};
        constexpr std::size_t SHARED_TOON_TEXTURE_COUNT{10};
        constexpr std::uint16_t BONE_FLAG_TAIL_IS_BONE{0x0001};
        constexpr std::uint16_t BONE_FLAG_INHERIT{0x0300};
        constexpr std::uint16_t BONE_FLAG_IK{0x0020};
        constexpr std::size_t AXIS_COUNT{3};
        constexpr std::uint8_t MAX_RIGID_BODY_GROUP{15};

        enum class VisitState : std::uint8_t {
            Unvisited,
            Visiting,
            Visited,
        };

        bool reference(std::int32_t index, std::size_t count, bool optional = false) {
            return (optional && index == NO_PMX_INDEX) ||
                   (index > NO_PMX_INDEX && static_cast<std::size_t>(index) < count);
        }

        bool acyclic(const std::vector<std::vector<std::size_t>>& edges) {
            std::vector<VisitState> state(edges.size());
            std::vector<std::pair<std::size_t, std::size_t>> stack;
            for (std::size_t root = 0; root < edges.size(); ++root) {
                if (state[root] != VisitState::Unvisited) {
                    continue;
                }
                state[root] = VisitState::Visiting;
                stack.emplace_back(root, 0);
                while (!stack.empty()) {
                    auto& [node, next] = stack.back();
                    if (next == edges[node].size()) {
                        state[node] = VisitState::Visited;
                        stack.pop_back();
                        continue;
                    }
                    const auto child = edges[node][next++];
                    if (state[child] == VisitState::Visiting) {
                        return false;
                    }
                    if (state[child] == VisitState::Unvisited) {
                        state[child] = VisitState::Visiting;
                        stack.emplace_back(child, 0);
                    }
                }
            }
            return true;
        }

        foundation::Result<void, AssetError> invalid(const char* message) {
            return foundation::Error(AssetError::InvalidAssetData, std::string("PMX: ") + message);
        }

        foundation::Result<void, AssetError> validate_mesh(const PMXData& data) {
            if ((data.version != PMX_VERSION_2_0 && data.version != PMX_VERSION_2_1) ||
                data.additional_uv_count > MAX_ADDITIONAL_UV_COUNT) {
                return invalid("invalid version or additional UV count");
            }
            if (data.vertices.empty()) {
                return invalid("model has no vertices");
            }
            for (const auto& vertex : data.vertices) {
                if (vertex.deform_type > (data.version == PMX_VERSION_2_1 ? PMXDeformType::QDEF
                                                                          : PMXDeformType::SDEF) ||
                    vertex.additional_uvs.size() != data.additional_uv_count) {
                    return invalid("invalid vertex deformation or UV count");
                }
                for (std::size_t i = 0; i < vertex.bones.size(); ++i) {
                    if (!reference(vertex.bones[i], data.bones.size(), true) ||
                        !std::isfinite(vertex.weights[i]) || vertex.weights[i] < 0) {
                        return invalid("invalid vertex bone or weight");
                    }
                }
                if (vertex.deform_type == PMXDeformType::BDEF4 ||
                    vertex.deform_type == PMXDeformType::QDEF) {
                    const auto total = vertex.weights[0] + vertex.weights[1] + vertex.weights[2] +
                                       vertex.weights[3];
                    if (!std::isfinite(total) || !(total > 0.0f)) {
                        return invalid(
                            "four-influence skinning requires a positive finite weight sum");
                    }
                }
                if (vertex.deform_type == PMXDeformType::SDEF) {
                    for (std::size_t axis = 0; axis < AXIS_COUNT; ++axis) {
                        if (!std::isfinite(vertex.sdef_center[axis]) ||
                            !std::isfinite(vertex.sdef_radius0[axis]) ||
                            !std::isfinite(vertex.sdef_radius1[axis])) {
                            return invalid("invalid spherical deformation parameters");
                        }
                    }
                }
            }
            if (data.indices.size() % TRIANGLE_VERTEX_COUNT != 0) {
                return invalid("incomplete triangle");
            }
            for (const auto index : data.indices) {
                if (!(index < data.vertices.size())) {
                    return invalid("vertex index out of range");
                }
            }
            std::size_t total_indices{};
            for (const auto& material : data.materials) {
                if (material.sphere_mode > PMXSphereMode::SubTexture ||
                    material.shared_toon > MAX_SHARED_TOON_MODE || material.index_count < 0 ||
                    material.index_count % TRIANGLE_VERTEX_COUNT != 0 ||
                    static_cast<std::size_t>(material.index_count) >
                        data.indices.size() - total_indices ||
                    !reference(material.texture, data.textures.size(), true) ||
                    !reference(material.sphere_texture, data.textures.size(), true) ||
                    (material.shared_toon == 0 &&
                        !reference(material.toon_texture, data.textures.size(), true)) ||
                    (material.shared_toon == MAX_SHARED_TOON_MODE &&
                        !reference(material.toon_texture, SHARED_TOON_TEXTURE_COUNT))) {
                    return invalid("invalid material range or texture reference");
                }
                total_indices += material.index_count;
            }
            if (total_indices != data.indices.size()) {
                return invalid("material ranges do not cover indices");
            }

            return {};
        }

        foundation::Result<void, AssetError> validate_bones(const PMXData& data) {
            std::vector<std::vector<std::size_t>> bone_edges(data.bones.size());
            for (std::size_t i = 0; i < data.bones.size(); ++i) {
                const auto& bone = data.bones[i];
                if (!reference(bone.parent, data.bones.size(), true) ||
                    ((bone.flags & BONE_FLAG_TAIL_IS_BONE) != 0 &&
                        !reference(bone.tail, data.bones.size(), true)) ||
                    ((bone.flags & BONE_FLAG_INHERIT) != 0 &&
                        !reference(bone.inherit_parent, data.bones.size(), true))) {
                    return invalid("bone reference out of range");
                }
                if (bone.parent > NO_PMX_INDEX) {
                    bone_edges[i].push_back(bone.parent);
                }
                if ((bone.flags & BONE_FLAG_INHERIT) != 0 && bone.inherit_parent > NO_PMX_INDEX) {
                    bone_edges[i].push_back(bone.inherit_parent);
                }
                if ((bone.flags & BONE_FLAG_IK) != 0) {
                    if (!reference(bone.ik_target, data.bones.size()) || bone.ik_iterations < 0) {
                        return invalid("invalid IK target or iterations");
                    }
                    for (const auto& link : bone.ik_links) {
                        if (!reference(link.bone, data.bones.size())) {
                            return invalid("IK link out of range");
                        }
                        for (std::size_t axis = 0; axis < AXIS_COUNT; ++axis) {
                            if (link.limited != 0 && link.lower[axis] > link.upper[axis]) {
                                return invalid("inverted IK angle limits");
                            }
                        }
                    }
                }
            }
            if (!acyclic(bone_edges)) {
                return invalid("cyclic bone hierarchy or inheritance");
            }

            return {};
        }

        foundation::Result<void, AssetError> validate_morphs(const PMXData& data) {
            std::vector<std::vector<std::size_t>> morph_edges(data.morphs.size());
            for (std::size_t i = 0; i < data.morphs.size(); ++i) {
                const auto& morph = data.morphs[i];
                if (morph.type > (data.version == PMX_VERSION_2_1 ? PMXMorphType::Impulse
                                                                  : PMXMorphType::Material)) {
                    return invalid("invalid morph type");
                }
                for (const auto& offset : morph.offsets) {
                    std::size_t count = data.vertices.size();
                    if (morph.type == PMXMorphType::Group || morph.type == PMXMorphType::Flip) {
                        count = data.morphs.size();
                    } else if (morph.type == PMXMorphType::Bone) {
                        count = data.bones.size();
                    } else if (morph.type == PMXMorphType::Material) {
                        count = data.materials.size();
                    } else if (morph.type == PMXMorphType::Impulse) {
                        count = data.rigid_bodies.size();
                    }
                    if (!reference(offset.index, count, morph.type == PMXMorphType::Material)) {
                        return invalid("morph reference out of range");
                    }
                    // Discrete selections are evaluated in source order and may refer to
                    // themselves.
                    if (morph.type == PMXMorphType::Group) {
                        morph_edges[i].push_back(offset.index);
                    }
                }
            }
            if (!acyclic(morph_edges)) {
                return invalid("cyclic morph references");
            }
            return {};
        }

        foundation::Result<void, AssetError> validate_display_frames(const PMXData& data) {
            for (const auto& frame : data.display_frames) {
                for (const auto& element : frame.elements) {
                    if (!reference(element.index,
                            element.type == 0 ? data.bones.size() : data.morphs.size())) {
                        return invalid("display reference out of range");
                    }
                }
            }
            return {};
        }

        foundation::Result<void, AssetError> validate_physics(const PMXData& data) {
            for (const auto& body : data.rigid_bodies) {
                if (body.shape > PMXRigidBodyShape::Capsule ||
                    body.mode > PMXRigidBodyMode::DynamicAdjustBone ||
                    body.group > MAX_RIGID_BODY_GROUP ||
                    !reference(body.bone, data.bones.size(), true)) {
                    return invalid("rigid body bone out of range");
                }
            }
            for (const auto& joint : data.joints) {
                if (joint.type > (data.version == PMX_VERSION_2_1 ? PMXJointType::Hinge
                                                                  : PMXJointType::SpringSixDof) ||
                    !reference(joint.body_a, data.rigid_bodies.size(), true) ||
                    !reference(joint.body_b, data.rigid_bodies.size(), true)) {
                    return invalid("joint body out of range");
                }
            }
            for (const auto& body : data.soft_bodies) {
                if (data.version != PMX_VERSION_2_1 || body.shape > PMXSoftBodyShape::Rope ||
                    body.group > MAX_RIGID_BODY_GROUP ||
                    body.aero_model < PMXAerodynamicModel::Point ||
                    body.aero_model > PMXAerodynamicModel::FaceOneSided ||
                    !reference(body.material, data.materials.size())) {
                    return invalid("soft body material out of range");
                }
                for (const auto& anchor : body.anchors) {
                    if (!reference(anchor.body, data.rigid_bodies.size()) ||
                        !reference(anchor.vertex, data.vertices.size())) {
                        return invalid("soft body anchor out of range");
                    }
                }
                for (const auto vertex : body.pinned_vertices) {
                    if (!reference(vertex, data.vertices.size())) {
                        return invalid("pinned vertex out of range");
                    }
                }
            }
            return {};
        }

    } // namespace

    foundation::Result<void, AssetError> validate(const PMXData& data) {
        // The first failure is observable through both parsing and conversion.
        for (const auto check : {validate_mesh,
                 validate_bones,
                 validate_morphs,
                 validate_display_frames,
                 validate_physics}) {
            auto result = check(data);
            if (result.is_err()) {
                return result;
            }
        }
        return {};
    }
} // namespace enishi::assets_system::pmx
