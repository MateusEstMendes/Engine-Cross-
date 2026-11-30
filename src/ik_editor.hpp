#pragma once

#include "two_bone_ik.hpp"

#include <imgui.h>
#include <string>

class Scene;

class IkEditor
{
public:
    bool enabled() const { return enabled_; }
    bool dragging() const { return drag_.has_value(); }
    bool choosingBone() const { return choosingBone_; }
    void drawModeControls(bool busy);
    void drawChainControls(Scene& scene);
    void chooseBone(Scene& scene, SkeletonNodeId bone);
    void resetDrag();
    bool drawViewport(Scene& scene, const glm::mat4& view, const glm::mat4& projection,
        const ImVec2& origin, const ImVec2& size, bool canStart, bool cameraOwnsMouse, bool moveTool,
        bool globalAxes);

private:
    enum class Handle { End, Pole, Axes };
    struct Drag
    {
        TwoBoneChain chain;
        TwoBoneGesture reference;
        Handle handle;
        ImVec2 cursorStart;
        glm::vec3 target;
        glm::vec3 pole;
        glm::vec3 poleStart;
        glm::mat4 axesStart;
        ImGuiID mouseId;
    };

    void beginDrag(Scene& scene, const TwoBoneChain& chain, const TwoBoneGesture& reference, Handle handle);
    void preview(Scene& scene) const;

    bool enabled_ = false;
    bool choosingBone_ = false;
    std::vector<SkeletonNodeId> chainDraft_;
    std::string diagnostic_;
    std::optional<Drag> drag_;
};
