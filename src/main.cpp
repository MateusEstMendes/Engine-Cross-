#include "scene.hpp"

#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>

#include <chrono>
#include <memory>
#include <type_traits>

namespace
{
using Clock = std::chrono::steady_clock;
using Window = std::unique_ptr<SDL_Window, decltype(&SDL_DestroyWindow)>;
using OpenGlContext =
    std::unique_ptr<std::remove_pointer_t<SDL_GLContext>, decltype(&SDL_GL_DestroyContext)>;

struct SdlSession
{
    ~SdlSession()
    {
        SDL_Quit();
    }
};

int reportSdlError(const char* operation)
{
    SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "%s: %s", operation, SDL_GetError());
    return 1;
}

const char* openGlString(GLenum name)
{
    const auto* value = glGetString(name);
    return value ? reinterpret_cast<const char*>(value) : "indisponivel";
}

bool initializeOpenGl()
{
    if (gladLoadGL(SDL_GL_GetProcAddress) == 0)
    {
        SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "GLAD falhou ao carregar o contexto OpenGL");
        return false;
    }

    const char* shadingLanguage = openGlString(GL_SHADING_LANGUAGE_VERSION);
    SDL_Log("OpenGL: %s | GLSL: %s", openGlString(GL_VERSION), shadingLanguage);
    SDL_Log("Driver: %s | Renderizador: %s", openGlString(GL_VENDOR), openGlString(GL_RENDERER));
    SDL_Log("GL_ARB_framebuffer_object: %s | GL_EXT_framebuffer_object: %s",
        GLAD_GL_ARB_framebuffer_object ? "sim" : "nao",
        GLAD_GL_EXT_framebuffer_object ? "sim" : "nao");

    int glslMajor = 0;
    int glslMinor = 0;
    if (!GLAD_GL_VERSION_2_1 ||
        SDL_sscanf(shadingLanguage, "%d.%d", &glslMajor, &glslMinor) != 2 ||
        glslMajor < 1 || (glslMajor == 1 && glslMinor < 20))
    {
        SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "Requer OpenGL 2.1 e GLSL 1.20 ou superiores");
        return false;
    }

    GLint depthBits = 0;
    glGetIntegerv(GL_DEPTH_BITS, &depthBits);
    if (depthBits < 16)
    {
        SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "Buffer de profundidade insuficiente: %d bits", depthBits);
        return false;
    }

    return true;
}

int runFrameLoop(SDL_Window* window, const Scene& scene, Clock::time_point startupTime)
{
    const SDL_WindowID windowId = SDL_GetWindowID(window);
    bool waitForEvents = false;
    bool firstFramePresented = false;

    for (;;)
    {
        // Eventos: a janela minimizada aguarda sem desenhar.
        if (waitForEvents && !SDL_WaitEvent(nullptr))
        {
            return reportSdlError("SDL_WaitEvent");
        }

        SDL_Event event;
        while (SDL_PollEvent(&event))
        {
            if (event.type == SDL_EVENT_QUIT ||
                (event.type == SDL_EVENT_WINDOW_CLOSE_REQUESTED && event.window.windowID == windowId))
            {
                return 0;
            }
        }

        if (SDL_GetWindowFlags(window) & SDL_WINDOW_MINIMIZED)
        {
            waitForEvents = true;
            continue;
        }

        // Atualização: o OpenGL usa pixels do framebuffer, mesmo com escala de tela.
        int pixelWidth = 0;
        int pixelHeight = 0;
        if (!SDL_GetWindowSizeInPixels(window, &pixelWidth, &pixelHeight))
        {
            return reportSdlError("SDL_GetWindowSizeInPixels");
        }
        waitForEvents = pixelWidth <= 0 || pixelHeight <= 0;
        if (waitForEvents)
        {
            continue;
        }

        // Desenho.
        scene.draw(pixelWidth, pixelHeight);

        // Apresentação.
        if (!SDL_GL_SwapWindow(window))
        {
            return reportSdlError("SDL_GL_SwapWindow");
        }
        if (!firstFramePresented)
        {
            const auto startupMilliseconds =
                std::chrono::duration<double, std::milli>(Clock::now() - startupTime).count();
            SDL_Log("Primeiro frame: %d x %d px em %.1f ms", pixelWidth, pixelHeight, startupMilliseconds);
            firstFramePresented = true;
        }
    }
}
}

int main(int, char**)
{
    const auto startupTime = Clock::now();
    // A ordem de declaração libera a cena, o contexto, a janela e então a SDL.
    const SdlSession sdl;
    if (!SDL_Init(SDL_INIT_VIDEO))
    {
        return reportSdlError("SDL_Init");
    }

    if (!SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 2) ||
        !SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 1) ||
        !SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1) ||
        !SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 16))
    {
        return reportSdlError("SDL_GL_SetAttribute");
    }

    const Window window(SDL_CreateWindow("EngineCross", 960, 540,
        SDL_WINDOW_OPENGL | SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY), SDL_DestroyWindow);
    if (!window)
    {
        return reportSdlError("SDL_CreateWindow");
    }

    const OpenGlContext context(SDL_GL_CreateContext(window.get()), SDL_GL_DestroyContext);
    if (!context)
    {
        return reportSdlError("SDL_GL_CreateContext");
    }
    if (!initializeOpenGl())
    {
        return 1;
    }

    Scene scene;
    if (!scene.initialize())
    {
        return 1;
    }

    return runFrameLoop(window.get(), scene, startupTime);
}
