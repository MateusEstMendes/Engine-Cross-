#pragma once

#include "fly_camera.hpp"
#include "ik_editor.hpp"
#include "native_editor.hpp"
#include "viewport_target.hpp"

#include <SDL3/SDL_video.h>
#include <array>
#include <string>

union SDL_Event;
class PoseHistory;
struct ImVec2;

struct EditorFrame
{
    int viewportWidth = 0;
    int viewportHeight = 0;
    bool docked = false;
    bool renderTargetFailed = false;
    double skinningMs = 0.0;
};

class Editor
{
public:
    Editor() = default;
    ~Editor();

    Editor(const Editor&) = delete;
    Editor& operator=(const Editor&) = delete;

    bool initialize(SDL_Window* window, SDL_GLContext context);
    void processEvent(const SDL_Event& event);
    void beginFrame();
    EditorFrame draw(Scene& scene, int pixelWidth, int pixelHeight, float deltaSeconds);

private:
    enum class PoseTool { Select, Move, Rotate, Scale };

    void drawPoseControls(Scene& scene);
    void drawPoseToolsMenu(Scene& scene);
    void drawMirrorPairs(Scene& scene);
    void cancelPoseDrag(PoseHistory& history);
    void resetPoseGizmo();
    void drawHierarchy(Scene& scene);
    bool drawPoseGizmo(Scene& scene, const glm::mat4& view, const glm::mat4& projection,
        const ImVec2& origin, const ImVec2& size, bool imageHovered);

    SDL_Window* window_ = nullptr;
    ViewportTarget viewportTarget_;
    FlyCamera camera_;
    NativeEditor nativeEditor_;
    IkEditor ikEditor_;
    bool contextCreated_ = false;
    bool platformStarted_ = false;
    bool rendererStarted_ = false;
    bool rightButtonDown_ = false;
    std::array<char, 4096> openPath_{};
    std::string droppedPath_;
    std::string importDiagnostic_;
    bool showOpenDialog_ = false;
    bool documentLayoutCreated_ = false;
    unsigned int poseDragItem_ = 0;
    std::uint64_t poseDragDocument_ = 0;
    PoseTool poseTool_ = PoseTool::Select;
    bool globalPoseAxes_ = false;
    bool showMirrorPairs_ = false;
    std::optional<SkeletonNodeId> mirrorLeft_;
    std::optional<SkeletonNodeId> mirrorRight_;
    bool mirrorPairRejected_ = false;
    std::optional<SkeletonNodeId> gizmoBone_;
    unsigned int gizmoMouseId_ = 0;
    glm::mat4 gizmoScaleStartWorld_{1.0f};
    glm::mat4 gizmoScaleStartLocal_{1.0f};
};
