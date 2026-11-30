#pragma once

#include "two_bone_ik.hpp"

#include <glm/vec3.hpp>

struct NativeTransform
{
    glm::vec3 translation{0.0f};
    glm::vec3 rotationDegrees{0.0f};
    glm::vec3 scale{1.0f};

    glm::mat4 matrix() const;
};

struct NativeBone
{
    SkeletonNodeId id;
    std::string name;
    std::optional<SkeletonNodeId> parent;
    NativeTransform local;
    bool connectedToParent = false;
};

enum class AttachmentShape { Block, Blade, Capsule };

struct NativeAttachment
{
    SkeletonNodeId bone;
    AttachmentShape shape;
    glm::vec3 offset{0.0f};
    glm::vec3 size{1.0f};
    glm::vec3 color{0.66f, 0.72f, 0.80f};
};

struct NativeRig
{
    std::string name = "Rig nativo";
    std::vector<NativeBone> bones;
    std::vector<NativeAttachment> attachments;
    std::vector<TwoBoneChain> ikChains;

    SkeletonNodeId addBone(std::optional<SkeletonNodeId> parent);
    NativeBone& bone(SkeletonNodeId id);
    const NativeBone& bone(SkeletonNodeId id) const;

private:
    SkeletonNodeId nextId_ = 0;
};

struct RigDocument;
RigDocument buildNativeDocument(NativeRig rig);
NativeRig armWithSword();
const char* attachmentShapeName(AttachmentShape shape);
