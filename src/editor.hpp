#pragma once

#include "viewport_target.hpp"

#include <SDL3/SDL_video.h>

union SDL_Event;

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
    bool draw(const Scene& scene, int pixelWidth, int pixelHeight);

private:
    ViewportTarget viewportTarget_;
    bool contextCreated_ = false;
    bool platformStarted_ = false;
    bool rendererStarted_ = false;
};
