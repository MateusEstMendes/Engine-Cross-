#include "benchmark.hpp"
#include "editor.hpp"
#include "scene.hpp"

#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>

#include <algorithm>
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

    return true;
}

int runFrameLoop(SDL_Window* window, Editor& editor, Scene& scene, Clock::time_point startupTime,
    bool benchmarkMode, const char* skinningPath)
{
    const SDL_WindowID windowId = SDL_GetWindowID(window);
    bool waitForEvents = false;
    bool firstFramePresented = false;
    auto previousUpdate = Clock::now();
    Benchmark benchmark;
    const auto initialDocument = scene.documentRevision();

    for (;;)
    {
        // Eventos: a janela minimizada aguarda sem desenhar.
        const bool resumed = waitForEvents;
        if (waitForEvents && !SDL_WaitEvent(nullptr))
        {
            return reportSdlError("SDL_WaitEvent");
        }

        SDL_Event event;
        while (SDL_PollEvent(&event))
        {
            editor.processEvent(event);
            if (event.type == SDL_EVENT_QUIT ||
                (event.type == SDL_EVENT_WINDOW_CLOSE_REQUESTED && event.window.windowID == windowId))
            {
                if (benchmarkMode)
                {
                    SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "Benchmark interrompido antes do fim da amostragem");
                }
                return benchmarkMode ? 1 : 0;
            }
        }

        const SDL_WindowFlags windowFlags = SDL_GetWindowFlags(window);
        if (benchmarkMode && !(windowFlags & SDL_WINDOW_MAXIMIZED))
        {
            SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "Benchmark interrompido: o editor deve permanecer maximizado");
            return 1;
        }
        if (windowFlags & SDL_WINDOW_MINIMIZED)
        {
            if (benchmarkMode)
            {
                SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "Benchmark interrompido: o editor foi minimizado");
                return 1;
            }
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
            if (benchmarkMode)
            {
                SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "Benchmark interrompido: a área do editor ficou vazia");
                return 1;
            }
            continue;
        }
        const auto updateTime = Clock::now();
        const float deltaSeconds = resumed ? 0.0f : std::chrono::duration<float>(updateTime - previousUpdate).count();
        previousUpdate = updateTime;
        editor.beginFrame();

        // Desenho.
        const EditorFrame frame = editor.draw(scene, pixelWidth, pixelHeight, deltaSeconds);
        if (skinningPath && (scene.documentRevision() != initialDocument || !scene.animation()->playing() ||
                scene.animation()->selected() != 0 || !scene.animation()->looping))
        {
            SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "Benchmark interrompido: o GLB precisa reproduzir o primeiro clipe em repetição");
            return 1;
        }
        const bool sceneDrawn = frame.viewportWidth > 0;
        if (benchmarkMode && frame.renderTargetFailed)
        {
            return 1;
        }
        if (benchmarkMode && ((sceneDrawn && !frame.docked) || (firstFramePresented && !sceneDrawn)))
        {
            SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "Benchmark interrompido: a viewport deve permanecer visível e acoplada");
            return 1;
        }

        // Apresentação.
        if (!SDL_GL_SwapWindow(window))
        {
            return reportSdlError("SDL_GL_SwapWindow");
        }
        const auto presentationTime = Clock::now();
        if (!firstFramePresented && sceneDrawn)
        {
            const auto startupMilliseconds =
                std::chrono::duration<double, std::milli>(presentationTime - startupTime).count();
            SDL_Log("Primeiro frame: %d x %d px em %.1f ms", pixelWidth, pixelHeight, startupMilliseconds);
            firstFramePresented = true;
        }
        if (benchmarkMode && sceneDrawn)
        {
            const auto result = benchmark.recordFrame(presentationTime, frame.viewportWidth, frame.viewportHeight,
                frame.skinningMs, skinningPath);
            if (result != Benchmark::Result::Running)
            {
                return result == Benchmark::Result::Passed ? 0 : 1;
            }
        }
    }
}
}

int main(int argc, char** argv)
{
    const auto startupTime = Clock::now();
    const bool scalarBenchmark = argc == 4 && SDL_strcmp(argv[3], "--scalar") == 0;
    const bool glbBenchmark = (argc == 3 || scalarBenchmark) && SDL_strcmp(argv[1], "--benchmark-glb") == 0;
    const bool benchmarkMode = glbBenchmark || (argc == 2 && SDL_strcmp(argv[1], "--benchmark") == 0);
    const bool openMode = argc == 3 && SDL_strcmp(argv[1], "--open") == 0;
    if (argc > 1 && !benchmarkMode && !openMode)
    {
        SDL_LogError(SDL_LOG_CATEGORY_APPLICATION,
            "Uso: EngineCross [--benchmark | --open arquivo.glb | --benchmark-glb arquivo.glb [--scalar]]");
        return 1;
    }
#ifndef ENGINE_CROSS_RELEASE
    if (benchmarkMode)
    {
        SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "O benchmark requer a configuração Release");
        return 1;
    }
#endif

    // O editor e a cena liberam recursos antes do contexto OpenGL, da janela e da SDL.
    const SdlSession sdl;
    if (!SDL_Init(SDL_INIT_VIDEO))
    {
        return reportSdlError("SDL_Init");
    }

    if (!SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 2) ||
        !SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 1) ||
        !SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1))
    {
        return reportSdlError("SDL_GL_SetAttribute");
    }

    const Window window(SDL_CreateWindow("EngineCross", 960, 540,
        SDL_WINDOW_OPENGL | SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY), SDL_DestroyWindow);
    if (!window)
    {
        return reportSdlError("SDL_CreateWindow");
    }
    if (benchmarkMode && (!SDL_MaximizeWindow(window.get()) || !SDL_SyncWindow(window.get())))
    {
        return reportSdlError("Falha ao maximizar a janela para o benchmark");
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

    const int requestedSwapInterval = benchmarkMode ? 0 : 1;
    if (!SDL_GL_SetSwapInterval(requestedSwapInterval))
    {
        return reportSdlError("SDL_GL_SetSwapInterval");
    }
    int swapInterval = 0;
    if (!SDL_GL_GetSwapInterval(&swapInterval))
    {
        return reportSdlError("SDL_GL_GetSwapInterval");
    }
    if (swapInterval != requestedSwapInterval)
    {
        SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "VSync: intervalo solicitado %d, obtido %d",
            requestedSwapInterval, swapInterval);
        return 1;
    }
    SDL_Log("VSync: %s (intervalo %d)", swapInterval == 0 ? "desligado" : "ligado", swapInterval);

    if (benchmarkMode)
    {
        const SDL_DisplayMode* display = SDL_GetDesktopDisplayMode(SDL_GetDisplayForWindow(window.get()));
        if (!display)
        {
            return reportSdlError("SDL_GetDesktopDisplayMode");
        }
        SDL_Log("Desktop: %d x %d px a %.2f Hz",
            static_cast<int>(display->w * display->pixel_density),
            static_cast<int>(display->h * display->pixel_density), display->refresh_rate);
    }

    Scene scene;
    if (!scene.initialize())
    {
        return 1;
    }
    std::string diagnostic;
    if (scalarBenchmark && glbBenchmark)
    {
        scene.setSkinningPath(SkinningPath::Scalar);
    }
    if ((openMode || glbBenchmark) && !scene.openGlb(argv[2], diagnostic))
    {
        SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "%s", diagnostic.c_str());
        return 1;
    }
    if (glbBenchmark)
    {
        const auto& meshes = scene.document()->meshes;
        if (!scene.animation() ||
            std::none_of(meshes.begin(), meshes.end(), [](const RigMesh& mesh) { return mesh.skin.has_value(); }))
        {
            SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "O benchmark GLB requer uma malha com skin e um clipe");
            return 1;
        }
        scene.animation()->play();
        if (!scene.animation()->playing())
        {
            SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "O primeiro clipe precisa ter duração positiva");
            return 1;
        }
        SDL_Log("Benchmark GLB: %s | clipe: %s", scene.document()->name.c_str(),
            scene.document()->clips.front().name.c_str());
    }

    Editor editor;
    if (!editor.initialize(window.get(), context.get()))
    {
        return 1;
    }

    return runFrameLoop(window.get(), editor, scene, startupTime, benchmarkMode,
        glbBenchmark ? (scalarBenchmark ? "escalar" : "SSE2") : nullptr);
}
