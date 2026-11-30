#pragma once

#include "fly_camera.hpp"
#include "native_editor.hpp"
#include "viewport_target.hpp"

#include <SDL3/SDL_video.h>
#include <array>
#include <string>

union SDL_Event;
class PoseHistory;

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
    void drawPoseControls(Scene& scene);
    void cancelPoseDrag(PoseHistory& history);

    SDL_Window* window_ = nullptr;
    ViewportTarget viewportTarget_;
    FlyCamera camera_;
    NativeEditor nativeEditor_;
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
};
