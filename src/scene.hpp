#pragma once

#include "rig_document.hpp"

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
    const RigDocument* document() const;
    AnimationPlayer* animation();
    void draw(const glm::mat4& view, int pixelWidth, int pixelHeight) const;

private:
    struct DocumentResources;
    std::unique_ptr<DocumentResources> document_;
    void replaceDocument(RigDocument document);
    GLuint program_ = 0;
    GLuint vertexBuffer_ = 0;
    GLuint indexBuffer_ = 0;
    GLint viewProjectionLocation_ = -1;
    GLint surfaceColorLocation_ = -1;
};
