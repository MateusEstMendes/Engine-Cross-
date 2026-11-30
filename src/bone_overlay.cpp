#include "bone_overlay.hpp"

#include <glm/ext/matrix_clip_space.hpp>
#include <glm/geometric.hpp>
#include <glm/vec4.hpp>

#include <algorithm>
#include <cmath>
#include <limits>

namespace
{
BoneWire makeWire(SkeletonNodeId id, glm::vec3 start, glm::vec3 end)
{
    float length = glm::length(end - start);
    if (length < 0.0001f)
    {
        start.y -= 0.09f;
        end.y += 0.09f;
        length = 0.18f;
    }
    const glm::vec3 direction = (end - start) / length;
    const glm::vec3 axis = std::abs(direction.y) < 0.9f ? glm::vec3(0, 1, 0) : glm::vec3(1, 0, 0);
    const glm::vec3 center = glm::mix(start, end, 0.25f);
    const float radius = std::clamp(length * 0.18f, 0.035f, 0.32f);
    const glm::vec3 side = glm::normalize(glm::cross(direction, axis)) * radius;
    const glm::vec3 other = glm::cross(direction, side);
    return {id, {start, end, center + side, center + other, center - side, center - other}};
}

bool clipSegment(glm::vec4& start, glm::vec4& end)
{
    for (std::size_t axis = 0; axis < 3; ++axis)
    {
        for (const float sign : {-1.0f, 1.0f})
        {
            const float from = start.w + sign * start[axis];
            const float to = end.w + sign * end[axis];
            if (from < 0.0f && to < 0.0f)
            {
                return false;
            }
            if (from < 0.0f)
            {
                start = glm::mix(start, end, from / (from - to));
            }
            else if (to < 0.0f)
            {
                end = glm::mix(start, end, from / (from - to));
            }
        }
    }
    return start.w > 0.0f && end.w > 0.0f;
}

glm::vec2 toPixels(const glm::vec3& ndc, const glm::vec2& sizePixels)
{
    // A imagem do ImGui tem origem superior, ao contrário do framebuffer.
    return (glm::vec2(ndc.x, -ndc.y) * 0.5f + 0.5f) * sizePixels;
}
}

glm::mat4 sceneViewProjection(const glm::mat4& view, int pixelWidth, int pixelHeight)
{
    return sceneProjection(pixelWidth, pixelHeight) * view;
}

glm::mat4 sceneProjection(int pixelWidth, int pixelHeight)
{
    const float aspect = static_cast<float>(pixelWidth) / static_cast<float>(pixelHeight);
    return glm::perspective(glm::radians(45.0f), aspect, 0.1f, 50.0f);
}

void buildBoneWires(const Skeleton& skeleton, const std::unordered_set<SkeletonNodeId>& ids,
    std::vector<BoneWire>& wires)
{
    wires.clear();
    wires.reserve(ids.size());
    for (const auto& node : skeleton.nodes())
    {
        if (ids.count(node.id))
        {
            const glm::vec3 end(skeleton.poseGlobal(node.id)[3]);
            const glm::vec3 start = node.parent ? glm::vec3(skeleton.poseGlobal(*node.parent)[3]) : end;
            wires.push_back(makeWire(node.id, start, end));
        }
    }
}

std::optional<SkeletonNodeId> pickBone(const std::vector<BoneWire>& wires, const glm::mat4& viewProjection,
    const glm::vec2& cursorPixels, const glm::vec2& sizePixels, float radiusPixels)
{
    if (cursorPixels.x < 0 || cursorPixels.y < 0 || cursorPixels.x >= sizePixels.x || cursorPixels.y >= sizePixels.y)
    {
        return std::nullopt;
    }
    std::optional<SkeletonNodeId> best;
    float bestDistance = std::numeric_limits<float>::infinity();
    float bestDepth = std::numeric_limits<float>::infinity();
    for (const auto& wire : wires)
    {
        std::array<glm::vec4, 6> clip;
        for (std::size_t point = 0; point < clip.size(); ++point)
        {
            clip[point] = viewProjection * glm::vec4(wire.points[point], 1.0f);
        }
        for (std::size_t index = 0; index <= boneEdges.size(); ++index)
        {
            // O eixo conta no clique, inclusive dentro de um octaedro largo.
            const auto edge = index == boneEdges.size() ? std::array<std::size_t, 2>{0, 1} : boneEdges[index];
            glm::vec4 start = clip[edge[0]];
            glm::vec4 end = clip[edge[1]];
            if (!clipSegment(start, end))
            {
                continue;
            }
            const glm::vec3 a(start / start.w);
            const glm::vec3 b(end / end.w);
            const glm::vec2 pixel = toPixels(a, sizePixels);
            const glm::vec2 segment = toPixels(b, sizePixels) - pixel;
            const float squared = glm::dot(segment, segment);
            const float t = squared > 0.0f ? std::clamp(glm::dot(cursorPixels - pixel, segment) / squared, 0.0f, 1.0f)
                : (a.z <= b.z ? 0.0f : 1.0f);
            const float distance = glm::length(cursorPixels - pixel - t * segment);
            const float depth = glm::mix(a.z, b.z, t);
            if (distance <= radiusPixels &&
                (distance < bestDistance - 0.25f || (std::abs(distance - bestDistance) <= 0.25f && depth < bestDepth)))
            {
                best = wire.id;
                bestDistance = distance;
                bestDepth = depth;
            }
        }
    }
    return best;
}
