#include "editor.hpp"

#include <SDL3/SDL.h>
#include <imgui.h>
#include <backends/imgui_impl_opengl2.h>
#include <backends/imgui_impl_sdl3.h>
#include <ImGuizmo.h>

#include <cmath>

Editor::~Editor()
{
    if (rendererStarted_)
    {
        ImGui_ImplOpenGL2_Shutdown();
    }
    if (platformStarted_)
    {
        ImGui_ImplSDL3_Shutdown();
    }
    if (contextCreated_)
    {
        ImGui::DestroyContext();
    }
}

bool Editor::initialize(SDL_Window* window, SDL_GLContext context)
{
    if (!viewportTarget_.initialize())
    {
        return false;
    }

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    contextCreated_ = true;
    ImGuiIO& io = ImGui::GetIO();
    io.ConfigFlags |= ImGuiConfigFlags_DockingEnable;
    io.IniFilename = nullptr;
    ImGui::StyleColorsDark();

    platformStarted_ = ImGui_ImplSDL3_InitForOpenGL(window, context);
    if (!platformStarted_)
    {
        SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "Falha ao iniciar o backend SDL3 do ImGui: %s", SDL_GetError());
        return false;
    }

    rendererStarted_ = ImGui_ImplOpenGL2_Init();
    if (!rendererStarted_)
    {
        SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "Falha ao iniciar o backend OpenGL do ImGui");
        return false;
    }
    return true;
}

void Editor::processEvent(const SDL_Event& event)
{
    ImGui_ImplSDL3_ProcessEvent(&event);
}

void Editor::beginFrame()
{
    ImGui_ImplOpenGL2_NewFrame();
    ImGui_ImplSDL3_NewFrame();
    ImGui::NewFrame();
}

bool Editor::draw(const Scene& scene, int pixelWidth, int pixelHeight)
{
    const ImGuiID dockspace = ImGui::DockSpaceOverViewport();
    ImGuizmo::BeginFrame();

    ImGui::SetNextWindowDockID(dockspace, ImGuiCond_FirstUseEver);
    ImDrawList* viewportDrawList = nullptr;
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));
    if (ImGui::Begin("Viewport", nullptr, ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse))
    {
        const ImVec2 available = ImGui::GetContentRegionAvail();
        const ImVec2 scale = ImGui::GetIO().DisplayFramebufferScale;
        // O layout usa unidades do ImGui. A textura usa os pixels do framebuffer.
        const int textureWidth = static_cast<int>(std::lround(available.x * scale.x));
        const int textureHeight = static_cast<int>(std::lround(available.y * scale.y));
        if (textureWidth > 0 && textureHeight > 0)
        {
            if (viewportTarget_.resize(textureWidth, textureHeight))
            {
                viewportTarget_.draw(scene);
                // A origem da textura OpenGL fica no canto inferior esquerdo.
                ImGui::Image(ImTextureRef(static_cast<ImTextureID>(viewportTarget_.colorTexture())),
                    available, ImVec2(0.0f, 1.0f), ImVec2(1.0f, 0.0f));
                if (ImGui::IsItemVisible())
                {
                    viewportDrawList = ImGui::GetWindowDrawList();
                }
            }
            else
            {
                ImGui::TextUnformatted("Framebuffer indisponível. Consulte o terminal.");
            }
        }
    }
    ImGui::End();
    ImGui::PopStyleVar();

    ImGui::Render();
    glViewport(0, 0, pixelWidth, pixelHeight);
    glDisable(GL_DEPTH_TEST);
    glClearColor(0.10f, 0.12f, 0.15f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT);
    ImDrawData* drawData = ImGui::GetDrawData();
    // A cena já desativou seu shader e desvinculou os buffers de vértices e índices.
    ImGui_ImplOpenGL2_RenderDrawData(drawData);
    // Na abertura, o ImGui pode calcular o layout sem apresentar o painel.
    for (const ImDrawList* drawList : drawData->CmdLists)
    {
        if (drawList == viewportDrawList)
        {
            return true;
        }
    }
    return false;
}
