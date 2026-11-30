#pragma once

#include "native_rig.hpp"

#include <array>

class Scene;

class NativeEditor
{
public:
    void draw(Scene& scene);

private:
    void drawBone(Scene& scene, const NativeRig& rig, SkeletonNodeId selected);
    std::optional<SkeletonNodeId> editingBone_;
    std::uint64_t editingDocument_ = 0;
    std::array<char, 128> name_{};
    std::optional<SkeletonNodeId> parent_;
    NativeTransform local_;
    AttachmentShape shape_ = AttachmentShape::Block;
    glm::vec3 offset_{0.35f, 0.0f, 0.0f};
    glm::vec3 size_{0.7f, 0.25f, 0.25f};
    std::string diagnostic_;
};
