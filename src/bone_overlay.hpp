#pragma once

#include "skeleton.hpp"

#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

#include <array>
#include <unordered_set>

struct BoneWire
{
    SkeletonNodeId id;
    std::array<glm::vec3, 6> points;
};

inline constexpr std::array<std::array<std::size_t, 2>, 12> boneEdges{{
    {0, 2}, {0, 3}, {0, 4}, {0, 5},
    {1, 2}, {1, 3}, {1, 4}, {1, 5},
    {2, 3}, {3, 4}, {4, 5}, {5, 2}
}};

glm::mat4 sceneViewProjection(const glm::mat4& view, int pixelWidth, int pixelHeight);
glm::mat4 sceneProjection(int pixelWidth, int pixelHeight);
void buildBoneWires(const Skeleton& skeleton, const std::unordered_set<SkeletonNodeId>& ids,
    std::vector<BoneWire>& wires);
std::optional<SkeletonNodeId> pickBone(const std::vector<BoneWire>& wires, const glm::mat4& viewProjection,
    const glm::vec2& cursorPixels, const glm::vec2& sizePixels, float radiusPixels);
