#pragma once

#include "animation.hpp"
#include "native_rig.hpp"

#include <glm/vec3.hpp>

#include <array>
#include <filesystem>
#include <string>

struct RigVertex
{
    glm::vec3 position{};
    glm::vec3 normal{};
};

struct VertexInfluences
{
    std::array<std::uint32_t, 4> joints{};
    std::array<float, 4> weights{};
};

struct RigJoint
{
    SkeletonNodeId node;
    glm::mat4 inverseBind{1.0f};
};

struct RigMesh
{
    SkeletonNodeId node;
    std::optional<std::size_t> skin;
    glm::vec3 color{1.0f};
    std::vector<RigVertex> vertices;
    std::vector<std::uint32_t> indices;
    std::vector<VertexInfluences> influences;
};

struct RigDocument
{
    std::string name;
    Skeleton skeleton;
    std::vector<std::vector<RigJoint>> skins;
    std::vector<RigMesh> meshes;
    std::vector<AnimationClip> clips;
    std::optional<NativeRig> native;
};

RigDocument importGlb(const std::filesystem::path& path);
