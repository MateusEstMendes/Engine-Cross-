#pragma once

#include <glad/gl.h>

class Scene;

class ViewportTarget
{
public:
    ViewportTarget() = default;
    ~ViewportTarget();

    ViewportTarget(const ViewportTarget&) = delete;
    ViewportTarget& operator=(const ViewportTarget&) = delete;

    bool initialize();
    bool resize(int pixelWidth, int pixelHeight);
    void draw(const Scene& scene) const;
    GLuint colorTexture() const;

private:
    struct FramebufferApi
    {
        PFNGLGENFRAMEBUFFERSPROC createFramebuffers;
        PFNGLDELETEFRAMEBUFFERSPROC deleteFramebuffers;
        PFNGLBINDFRAMEBUFFERPROC bindFramebuffer;
        PFNGLCHECKFRAMEBUFFERSTATUSPROC checkStatus;
        PFNGLFRAMEBUFFERTEXTURE2DPROC attachTexture;
        PFNGLGENRENDERBUFFERSPROC createRenderbuffers;
        PFNGLDELETERENDERBUFFERSPROC deleteRenderbuffers;
        PFNGLBINDRENDERBUFFERPROC bindRenderbuffer;
        PFNGLRENDERBUFFERSTORAGEPROC allocateRenderbuffer;
        PFNGLFRAMEBUFFERRENDERBUFFERPROC attachRenderbuffer;

        bool available() const;
    };

    FramebufferApi api_{};
    GLuint framebuffer_ = 0;
    GLuint colorTexture_ = 0;
    GLuint depthBuffer_ = 0;
    int pixelWidth_ = 0;
    int pixelHeight_ = 0;
    bool complete_ = false;
};
