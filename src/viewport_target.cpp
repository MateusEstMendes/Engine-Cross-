#include "viewport_target.hpp"

#include "scene.hpp"

#include <SDL3/SDL.h>

bool ViewportTarget::FramebufferApi::available() const
{
    return createFramebuffers && deleteFramebuffers && bindFramebuffer && checkStatus &&
        attachTexture && createRenderbuffers && deleteRenderbuffers && bindRenderbuffer &&
        allocateRenderbuffer && attachRenderbuffer;
}

ViewportTarget::~ViewportTarget()
{
    if (framebuffer_ != 0)
    {
        api_.deleteFramebuffers(1, &framebuffer_);
    }
    if (depthBuffer_ != 0)
    {
        api_.deleteRenderbuffers(1, &depthBuffer_);
    }
    if (colorTexture_ != 0)
    {
        glDeleteTextures(1, &colorTexture_);
    }
}

bool ViewportTarget::initialize()
{
    const FramebufferApi arb{
        glGenFramebuffers, glDeleteFramebuffers, glBindFramebuffer, glCheckFramebufferStatus,
        glFramebufferTexture2D, glGenRenderbuffers, glDeleteRenderbuffers, glBindRenderbuffer,
        glRenderbufferStorage, glFramebufferRenderbuffer,
    };
    const FramebufferApi ext{
        glGenFramebuffersEXT, glDeleteFramebuffersEXT, glBindFramebufferEXT, glCheckFramebufferStatusEXT,
        glFramebufferTexture2DEXT, glGenRenderbuffersEXT, glDeleteRenderbuffersEXT, glBindRenderbufferEXT,
        glRenderbufferStorageEXT, glFramebufferRenderbufferEXT,
    };
    if (GLAD_GL_ARB_framebuffer_object && arb.available())
    {
        api_ = arb;
        SDL_Log("Framebuffer da viewport: ARB");
    }
    else if (GLAD_GL_EXT_framebuffer_object && ext.available())
    {
        api_ = ext;
        SDL_Log("Framebuffer da viewport: EXT");
    }
    else
    {
        SDL_LogError(SDL_LOG_CATEGORY_APPLICATION,
            "A viewport requer GL_ARB_framebuffer_object ou GL_EXT_framebuffer_object com funções disponíveis");
        return false;
    }

    api_.createFramebuffers(1, &framebuffer_);
    api_.createRenderbuffers(1, &depthBuffer_);
    glGenTextures(1, &colorTexture_);
    if (framebuffer_ == 0 || depthBuffer_ == 0 || colorTexture_ == 0)
    {
        SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "Falha ao criar os buffers da viewport");
        return false;
    }

    glBindTexture(GL_TEXTURE_2D, colorTexture_);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glBindTexture(GL_TEXTURE_2D, 0);
    return true;
}

bool ViewportTarget::resize(int pixelWidth, int pixelHeight)
{
    if (pixelWidth == pixelWidth_ && pixelHeight == pixelHeight_)
    {
        return complete_;
    }
    pixelWidth_ = pixelWidth;
    pixelHeight_ = pixelHeight;

    glBindTexture(GL_TEXTURE_2D, colorTexture_);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, pixelWidth_, pixelHeight_,
        0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
    api_.bindRenderbuffer(GL_RENDERBUFFER, depthBuffer_);
    api_.allocateRenderbuffer(GL_RENDERBUFFER, GL_DEPTH_COMPONENT16, pixelWidth_, pixelHeight_);

    // Os enumeradores usados aqui têm os mesmos valores nas extensões ARB e EXT.
    api_.bindFramebuffer(GL_FRAMEBUFFER, framebuffer_);
    api_.attachTexture(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, colorTexture_, 0);
    api_.attachRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, depthBuffer_);
    const GLenum status = api_.checkStatus(GL_FRAMEBUFFER);
    api_.bindFramebuffer(GL_FRAMEBUFFER, 0);
    api_.bindRenderbuffer(GL_RENDERBUFFER, 0);
    glBindTexture(GL_TEXTURE_2D, 0);

    const GLenum error = glGetError();
    complete_ = status == GL_FRAMEBUFFER_COMPLETE && error == GL_NO_ERROR;
    if (!complete_)
    {
        SDL_LogError(SDL_LOG_CATEGORY_APPLICATION,
            "Framebuffer da viewport indisponível (%d x %d px, status 0x%04X, OpenGL 0x%04X)",
            pixelWidth_, pixelHeight_, status, error);
    }
    return complete_;
}

void ViewportTarget::draw(const Scene& scene, const glm::mat4& view) const
{
    api_.bindFramebuffer(GL_FRAMEBUFFER, framebuffer_);
    scene.draw(view, pixelWidth_, pixelHeight_);
    api_.bindFramebuffer(GL_FRAMEBUFFER, 0);
}

GLuint ViewportTarget::colorTexture() const
{
    return colorTexture_;
}
