#pragma once

#include "skinning.hpp"
#include "bone_overlay.hpp"
#include "pose_tools.hpp"

#include <glad/gl.h>
#include <glm/mat4x4.hpp>
#include <memory>

class Scene
{
public:
    Scene();
    ~Scene();

    Scene(const Scene&) = delete;
    Scene& operator=(const Scene&) = delete;

    bool initialize();
    bool openGlb(const std::string& path, std::string& diagnostic);
    bool setNativeRig(NativeRig rig, std::optional<SkeletonNodeId> selection, std::string& diagnostic);
    std::uint64_t documentRevision() const { return documentRevision_; }
    const RigDocument* document() const;
    AnimationPlayer* animation();
    void setPoseMode(bool enabled);
    PoseHistory* poseHistory();
    PoseTools* poseTools();
    const std::vector<TwoBoneChain>& ikChains() const;
    bool configureIkChain(const TwoBoneChain& chain);
    void removeIkChain(SkeletonNodeId end);
    double updateGeometry();
    void setSkinningPath(SkinningPath path);
    bool isBone(SkeletonNodeId node) const;
    bool canTranslateFk(SkeletonNodeId node) const;
    std::optional<SkeletonNodeId> selectedBone() const;
    void selectBone(std::optional<SkeletonNodeId> bone);
    void updateBoneWires();
    const std::vector<BoneWire>& boneWires() const;
    void draw(const glm::mat4& view, int pixelWidth, int pixelHeight) const;

private:
    struct DocumentResources;
    std::unique_ptr<DocumentResources> document_;
    std::uint64_t documentRevision_ = 0;
    void replaceDocument(RigDocument document);
    GLuint program_ = 0;
    GLuint vertexBuffer_ = 0;
    GLuint indexBuffer_ = 0;
    GLint viewProjectionLocation_ = -1;
    GLint normalTransformLocation_ = -1;
    GLint surfaceColorLocation_ = -1;
    SkinningPath skinningPath_ = SkinningPath::Sse2;
};
