#pragma once

#include <glm/glm.hpp>

struct SDL_Window;
union SDL_Event;

class FlyCamera
{
public:
    FlyCamera();
    ~FlyCamera();

    FlyCamera(const FlyCamera&) = delete;
    FlyCamera& operator=(const FlyCamera&) = delete;

    void capture(SDL_Window* window);
    void processEvent(const SDL_Event& event);
    void adjustSpeed(float wheelSteps);
    void update(float deltaSeconds);
    glm::mat4 viewMatrix() const;
    bool isCaptured() const;

private:
    void release();
    glm::vec3 forward() const;

    SDL_Window* capturedWindow_ = nullptr;
    glm::vec3 position_{4.0f, 3.0f, 5.0f};
    float yaw_ = 0.0f;
    float pitch_ = 0.0f;
    float speed_ = 4.0f;
};
