#include "fly_camera.hpp"

#include <SDL3/SDL.h>
#include <glm/ext/matrix_transform.hpp>
#include <glm/gtc/constants.hpp>

#include <algorithm>
#include <cmath>

namespace
{
constexpr glm::vec3 worldUp(0.0f, 1.0f, 0.0f);
constexpr float mouseSensitivity = 0.0025f;
constexpr float pitchLimit = glm::radians(89.0f);
}

FlyCamera::FlyCamera()
{
    const glm::vec3 initialDirection = glm::normalize(glm::vec3(0.0f, 0.35f, 0.0f) - position_);
    yaw_ = std::atan2(initialDirection.z, initialDirection.x);
    pitch_ = std::asin(initialDirection.y);
}

FlyCamera::~FlyCamera()
{
    release();
}

void FlyCamera::capture(SDL_Window* window)
{
    if (capturedWindow_ || !(SDL_GetWindowFlags(window) & SDL_WINDOW_INPUT_FOCUS))
    {
        return;
    }
    // O modo relativo confina e oculta o cursor na janela com foco.
    if (SDL_SetWindowRelativeMouseMode(window, true))
    {
        capturedWindow_ = window;
    }
    else
    {
        SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "Falha ao capturar o mouse: %s", SDL_GetError());
    }
}

void FlyCamera::release()
{
    if (capturedWindow_ && !SDL_SetWindowRelativeMouseMode(capturedWindow_, false))
    {
        SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "Falha ao liberar o mouse: %s", SDL_GetError());
    }
    capturedWindow_ = nullptr;
}

void FlyCamera::processEvent(const SDL_Event& event)
{
    if (!capturedWindow_)
    {
        return;
    }

    const SDL_WindowID windowId = SDL_GetWindowID(capturedWindow_);
    switch (event.type)
    {
    case SDL_EVENT_WINDOW_FOCUS_LOST:
    case SDL_EVENT_WINDOW_MINIMIZED:
        if (event.window.windowID == windowId)
        {
            release();
        }
        break;
    case SDL_EVENT_MOUSE_BUTTON_UP:
        if (event.button.windowID == windowId && event.button.button == SDL_BUTTON_RIGHT)
        {
            release();
        }
        break;
    case SDL_EVENT_MOUSE_MOTION:
        if (event.motion.windowID == windowId)
        {
            yaw_ = std::remainder(yaw_ + event.motion.xrel * mouseSensitivity, glm::two_pi<float>());
            pitch_ = std::clamp(pitch_ - event.motion.yrel * mouseSensitivity, -pitchLimit, pitchLimit);
        }
        break;
    }
}

void FlyCamera::adjustSpeed(float wheelSteps)
{
    speed_ = std::clamp(speed_ * std::pow(1.25f, wheelSteps), 0.25f, 32.0f);
}

void FlyCamera::update(float deltaSeconds)
{
    if (!capturedWindow_)
    {
        return;
    }
    const bool* keys = SDL_GetKeyboardState(nullptr);
    const int front = keys[SDL_SCANCODE_W] - keys[SDL_SCANCODE_S];
    const int side = keys[SDL_SCANCODE_D] - keys[SDL_SCANCODE_A];
    if (front == 0 && side == 0)
    {
        return;
    }

    const glm::vec3 direction = forward();
    const glm::vec3 right = glm::normalize(glm::cross(direction, worldUp));
    const glm::vec3 movement = direction * static_cast<float>(front) + right * static_cast<float>(side);
    // Limita o passo após uma pausa e mantém a mesma velocidade nas diagonais.
    position_ += glm::normalize(movement) * (speed_ * std::min(deltaSeconds, 0.1f));
}

glm::mat4 FlyCamera::viewMatrix() const
{
    return glm::lookAt(position_, position_ + forward(), worldUp);
}

bool FlyCamera::isCaptured() const
{
    return capturedWindow_ != nullptr;
}

glm::vec3 FlyCamera::forward() const
{
    const float horizontal = std::cos(pitch_);
    return {std::cos(yaw_) * horizontal, std::sin(pitch_), std::sin(yaw_) * horizontal};
}
