#pragma once

#include <glm/mat4x4.hpp>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

using SkeletonNodeId = std::uint32_t;

struct SkeletonNode
{
    SkeletonNodeId id;
    std::string name;
    std::optional<SkeletonNodeId> parent;
    glm::mat4 restLocal{1.0f};
};

class Skeleton
{
public:
    // Os IDs podem vir em qualquer ordem. A hierarquia é validada na construção.
    explicit Skeleton(std::vector<SkeletonNode> nodes);

    const std::vector<SkeletonNode>& nodes() const;
    std::optional<SkeletonNodeId> parent(SkeletonNodeId id) const;
    const glm::mat4& restGlobal(SkeletonNodeId id) const;
    const glm::mat4& poseLocal(SkeletonNodeId id) const;
    const glm::mat4& poseGlobal(SkeletonNodeId id) const;
    void setPoseLocal(SkeletonNodeId id, const glm::mat4& transform);
    void resetPose();
    std::uint64_t poseRevision() const { return poseRevision_; }

private:
    std::vector<SkeletonNode> nodes_;
    std::unordered_map<SkeletonNodeId, std::size_t> nodeIndices_;
    std::vector<std::optional<std::size_t>> parentIndices_;
    std::vector<std::size_t> evaluationOrder_;
    std::vector<glm::mat4> restGlobals_;
    std::vector<glm::mat4> poseLocals_;
    mutable std::vector<glm::mat4> poseGlobals_;
    mutable bool poseGlobalsDirty_ = false;
    std::uint64_t poseRevision_ = 0;
};
