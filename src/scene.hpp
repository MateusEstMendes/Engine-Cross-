#pragma once

#include <glad/gl.h>
#include <glm/mat4x4.hpp>

class Scene
{
public:
    Scene() = default;
    ~Scene();

    Scene(const Scene&) = delete;
    Scene& operator=(const Scene&) = delete;

    bool initialize();
    void draw(const glm::mat4& view, int pixelWidth, int pixelHeight) const;

private:
    GLuint program_ = 0;
    GLuint vertexBuffer_ = 0;
    GLuint indexBuffer_ = 0;
    GLint viewProjectionLocation_ = -1;
    GLint surfaceColorLocation_ = -1;
};
