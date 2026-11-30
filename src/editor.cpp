#include "editor.hpp"
#include "scene.hpp"

#include <SDL3/SDL.h>
#include <imgui.h>
#include <imgui_internal.h>
#include <backends/imgui_impl_opengl2.h>
#include <backends/imgui_impl_sdl3.h>
#include <ImGuizmo.h>

#include <algorithm>
#include <cmath>
#include <utility>

namespace
{
void dockDocumentPanels(ImGuiID dockspace)
{
    ImGuiID center = dockspace;
    const ImGuiID sidebar = ImGui::DockBuilderSplitNode(center, ImGuiDir_Right, 0.32f, nullptr, &center);
    if (sidebar)
    {
        ImGuiID hierarchy = sidebar;
        const ImGuiID inspector = ImGui::DockBuilderSplitNode(hierarchy, ImGuiDir_Down, 0.64f, nullptr, &hierarchy);
        ImGui::DockBuilderDockWindow("Hierarquia", hierarchy);
        ImGui::DockBuilderDockWindow("Animação", inspector);
        ImGui::DockBuilderDockWindow("Rig nativo", inspector);
        ImGui::DockBuilderDockWindow("Pose", inspector);
        ImGui::DockBuilderFinish(dockspace);
    }
}

void drawHierarchy(Scene& scene)
{
    const auto* document = scene.document();
    if (!document)
    {
        return;
    }
    if (ImGui::Begin("Hierarquia"))
    {
        ImGui::TextUnformatted(document->name.c_str());
        const auto& nodes = document->skeleton.nodes();
        std::unordered_map<SkeletonNodeId, std::vector<const SkeletonNode*>> children;
        std::vector<const SkeletonNode*> roots;
        for (const auto& node : nodes)
        {
            if (node.parent)
            {
                children[*node.parent].push_back(&node);
            }
            else
            {
                roots.push_back(&node);
            }
        }
        struct Row
        {
            const SkeletonNode* node;
            int depth;
        };
        std::vector<Row> rows;
        for (auto root = roots.rbegin(); root != roots.rend(); ++root)
        {
            rows.push_back({*root, 0});
        }
        while (!rows.empty())
        {
            const auto row = rows.back();
            rows.pop_back();
            const auto& node = *row.node;
            const float indent = row.depth * ImGui::GetStyle().IndentSpacing;
            if (indent > 0.0f)
            {
                ImGui::Indent(indent);
            }
            if (scene.isBone(node.id))
            {
                ImGui::PushID(static_cast<int>(node.id));
                if (ImGui::Selectable(node.name.c_str(), scene.selectedBone() == node.id))
                {
                    scene.selectBone(node.id);
                }
                ImGui::PopID();
            }
            else
            {
                ImGui::TextDisabled("%s", node.name.c_str());
            }
            if (indent > 0.0f)
            {
                ImGui::Unindent(indent);
            }
            const auto branch = children.find(node.id);
            if (branch != children.end())
            {
                for (auto child = branch->second.rbegin(); child != branch->second.rend(); ++child)
                {
                    rows.push_back({*child, row.depth + 1});
                }
            }
        }
    }
    ImGui::End();
}

void drawAnimationControls(Scene& scene, float deltaSeconds)
{
    auto* player = scene.animation();
    if (!player)
    {
        return;
    }
    player->update(deltaSeconds);
    const auto& clips = scene.document()->clips;
    ImGui::SetNextWindowSize(ImVec2(340.0f, 120.0f), ImGuiCond_FirstUseEver);
    const auto* viewport = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(ImVec2(viewport->WorkPos.x + viewport->WorkSize.x - 350.0f,
        viewport->WorkPos.y + 10.0f), ImGuiCond_FirstUseEver);
    if (ImGui::Begin("Animação"))
    {
        if (ImGui::BeginCombo("Clipe", clips[player->selected()].name.c_str()))
        {
            for (std::size_t index = 0; index < clips.size(); ++index)
            {
                ImGui::PushID(static_cast<int>(index));
                const bool selected = index == player->selected();
                if (ImGui::Selectable(clips[index].name.c_str(), selected))
                {
                    player->select(index);
                }
                if (selected)
                {
                    ImGui::SetItemDefaultFocus();
                }
                ImGui::PopID();
            }
            ImGui::EndCombo();
        }
        if (ImGui::Button(player->playing() ? "Pausar" : "Reproduzir"))
        {
            if (player->playing())
            {
                player->pause();
            }
            else
            {
                player->play();
            }
        }
        ImGui::SameLine();
        if (ImGui::Button("Voltar ao início"))
        {
            player->pause();
            player->seek(0.0f);
        }
        ImGui::SameLine();
        ImGui::Checkbox("Repetir", &player->looping);
        float time = player->time();
        if (ImGui::SliderFloat("Tempo", &time, 0.0f, clips[player->selected()].duration, "%.2f s"))
        {
            player->seek(time);
        }
    }
    ImGui::End();
}
}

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
    window_ = window;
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
    if (event.type == SDL_EVENT_DROP_FILE && event.drop.windowID == SDL_GetWindowID(window_) && event.drop.data)
    {
        droppedPath_ = event.drop.data;
    }
    camera_.processEvent(event);
    if ((event.type == SDL_EVENT_MOUSE_BUTTON_DOWN || event.type == SDL_EVENT_MOUSE_BUTTON_UP) &&
        event.button.button == SDL_BUTTON_RIGHT && event.button.windowID == SDL_GetWindowID(window_))
    {
        rightButtonDown_ = event.type == SDL_EVENT_MOUSE_BUTTON_DOWN;
    }
    else if ((event.type == SDL_EVENT_WINDOW_FOCUS_LOST || event.type == SDL_EVENT_WINDOW_MINIMIZED) &&
        event.window.windowID == SDL_GetWindowID(window_))
    {
        rightButtonDown_ = false;
    }
    ImGui_ImplSDL3_ProcessEvent(&event);
}

void Editor::beginFrame()
{
    ImGui_ImplOpenGL2_NewFrame();
    ImGui_ImplSDL3_NewFrame();
    ImGui::NewFrame();
}

void Editor::cancelPoseDrag(PoseHistory& history)
{
    history.cancel();
    if (poseDragItem_ != 0 && ImGui::GetActiveID() == poseDragItem_)
    {
        ImGui::ClearActiveID();
    }
    poseDragItem_ = 0;
}

void Editor::drawPoseControls(Scene& scene)
{
    auto* history = scene.poseHistory();
    if (poseDragDocument_ != scene.documentRevision() || !history)
    {
        if (poseDragItem_ != 0 && ImGui::GetActiveID() == poseDragItem_)
        {
            ImGui::ClearActiveID();
        }
        poseDragItem_ = 0;
        poseDragDocument_ = scene.documentRevision();
    }
    if (!history)
    {
        return;
    }

    const auto& io = ImGui::GetIO();
    if (history->active() && ImGui::IsKeyPressed(ImGuiKey_Escape, false))
    {
        cancelPoseDrag(*history);
    }
    if (!io.WantTextInput && !camera_.isCaptured() && !ImGui::GetTopMostPopupModal())
    {
        if (ImGui::Shortcut(ImGuiMod_Ctrl | ImGuiKey_Z, ImGuiInputFlags_RouteGlobal))
        {
            history->undo();
        }
        if (ImGui::Shortcut(ImGuiMod_Ctrl | ImGuiKey_Y, ImGuiInputFlags_RouteGlobal))
        {
            history->redo();
        }
    }

    bool dragItemVisible = false;
    if (ImGui::Begin("Pose"))
    {
        ImGui::BeginDisabled(!history->canUndo());
        if (ImGui::Button("Desfazer"))
        {
            history->undo();
        }
        ImGui::EndDisabled();
        ImGui::SameLine();
        ImGui::BeginDisabled(!history->canRedo());
        if (ImGui::Button("Refazer"))
        {
            history->redo();
        }
        ImGui::EndDisabled();

        if (const auto bone = scene.selectedBone())
        {
            auto local = scene.document()->skeleton.poseLocal(*bone);
            ImGui::PushID(static_cast<int>(*bone));
            ImGui::TextUnformatted("Translação local");
            const char* axes[] = {"X", "Y", "Z"};
            for (int axis = 0; axis < 3; ++axis)
            {
                const bool changed = ImGui::DragFloat(axes[axis], &local[3][axis], 0.01f, 0.0f, 0.0f,
                    "%.3f", ImGuiSliderFlags_NoInput);
                const ImGuiID item = ImGui::GetItemID();
                if (ImGui::IsItemActivated() && history->begin())
                {
                    poseDragItem_ = item;
                }
                if (poseDragItem_ != item)
                {
                    continue;
                }
                dragItemVisible = true;
                if (changed)
                {
                    history->preview(*bone, local);
                }
                if (ImGui::IsItemDeactivated())
                {
                    // Só a soltura do botão confirma o arraste.
                    if (ImGui::IsMouseReleased(ImGuiMouseButton_Left) && !io.AppFocusLost)
                    {
                        history->commit();
                        poseDragItem_ = 0;
                    }
                    else
                    {
                        cancelPoseDrag(*history);
                    }
                }
            }
            ImGui::PopID();
        }
        else
        {
            ImGui::TextUnformatted("Selecione um osso na hierarquia ou na viewport.");
        }
    }
    ImGui::End();
    if (poseDragItem_ != 0 && (!dragItemVisible || io.AppFocusLost))
    {
        cancelPoseDrag(*history);
    }
}

EditorFrame Editor::draw(Scene& scene, int pixelWidth, int pixelHeight, float deltaSeconds)
{
    if (!droppedPath_.empty())
    {
        if (!scene.openGlb(droppedPath_, importDiagnostic_))
        {
            showOpenDialog_ = true;
        }
        droppedPath_.clear();
    }
    if (ImGui::BeginMainMenuBar())
    {
        if (ImGui::BeginMenu("Arquivo"))
        {
            if (ImGui::MenuItem("Abrir GLB…"))
            {
                showOpenDialog_ = true;
            }
            if (ImGui::MenuItem("Novo rig vazio"))
            {
                scene.setNativeRig(NativeRig{}, std::nullopt, importDiagnostic_);
                showOpenDialog_ = !importDiagnostic_.empty();
            }
            if (ImGui::MenuItem("Braço com espada"))
            {
                auto rig = armWithSword();
                const auto arm = rig.bones.front().id;
                scene.setNativeRig(std::move(rig), arm, importDiagnostic_);
                showOpenDialog_ = !importDiagnostic_.empty();
            }
            ImGui::EndMenu();
        }
        const bool posing = scene.poseHistory() != nullptr;
        if (ImGui::MenuItem("Modo Pose", nullptr, posing, scene.document() != nullptr))
        {
            scene.setPoseMode(!posing);
            if (!posing)
            {
                ImGui::SetWindowFocus("Pose");
            }
        }
        ImGui::EndMainMenuBar();
    }
    if (showOpenDialog_)
    {
        ImGui::OpenPopup("Abrir GLB");
        showOpenDialog_ = false;
    }
    if (ImGui::BeginPopupModal("Abrir GLB", nullptr, ImGuiWindowFlags_AlwaysAutoResize))
    {
        ImGui::SetNextItemWidth(460.0f);
        const bool entered = ImGui::InputText("Caminho", openPath_.data(), openPath_.size(),
            ImGuiInputTextFlags_EnterReturnsTrue);
        if ((ImGui::Button("Abrir") || entered) && scene.openGlb(openPath_.data(), importDiagnostic_))
        {
            ImGui::CloseCurrentPopup();
        }
        ImGui::SameLine();
        if (ImGui::Button("Fechar"))
        {
            importDiagnostic_.clear();
            ImGui::CloseCurrentPopup();
        }
        if (!importDiagnostic_.empty())
        {
            ImGui::TextUnformatted(importDiagnostic_.c_str());
        }
        ImGui::EndPopup();
    }

    const ImGuiID dockspace = ImGui::DockSpaceOverViewport();
    if (scene.document() && !documentLayoutCreated_)
    {
        dockDocumentPanels(dockspace);
        documentLayoutCreated_ = true;
    }
    ImGuizmo::BeginFrame();
    drawAnimationControls(scene, deltaSeconds);
    drawHierarchy(scene);
    if (!scene.poseHistory())
    {
        nativeEditor_.draw(scene);
    }
    drawPoseControls(scene);
    // Aplica a pose do frame antes de atualizar a malha, a seleção e a renderização.
    const double skinningMs = scene.updateGeometry();
    scene.updateBoneWires();

    ImGui::SetNextWindowDockID(dockspace, ImGuiCond_FirstUseEver);
    ImDrawList* viewportDrawList = nullptr;
    EditorFrame frame;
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
                // A origem da textura OpenGL fica no canto inferior esquerdo.
                ImGui::Image(ImTextureRef(static_cast<ImTextureID>(viewportTarget_.colorTexture())),
                    available, ImVec2(0.0f, 1.0f), ImVec2(1.0f, 0.0f));
                const bool sceneHovered = ImGui::IsItemHovered();
                // A fila do ImGui pode entregar o clique depois de o SDL já ter recebido a soltura.
                if (sceneHovered && rightButtonDown_ && ImGui::IsMouseClicked(ImGuiMouseButton_Right))
                {
                    camera_.capture(window_);
                }
                const float wheelSteps = ImGui::GetIO().MouseWheel;
                if (wheelSteps != 0.0f && (sceneHovered || camera_.isCaptured()))
                {
                    camera_.adjustSpeed(wheelSteps);
                }
                camera_.update(deltaSeconds);
                const auto view = camera_.viewMatrix();
                // Só aceita cliques na imagem e fora da captura com o botão direito.
                if (!scene.boneWires().empty() && sceneHovered && !rightButtonDown_ && !camera_.isCaptured() &&
                    ImGui::IsMouseClicked(ImGuiMouseButton_Left))
                {
                    const ImVec2 origin = ImGui::GetItemRectMin();
                    const ImVec2 mouse = ImGui::GetIO().MousePos;
                    const glm::vec2 pixels(textureWidth, textureHeight);
                    const glm::vec2 ratio = pixels / glm::vec2(available.x, available.y);
                    const glm::vec2 cursor = glm::vec2(mouse.x - origin.x, mouse.y - origin.y) * ratio;
                    scene.selectBone(pickBone(scene.boneWires(), sceneViewProjection(view, textureWidth, textureHeight),
                        cursor, pixels, 8.0f * std::max(ratio.x, ratio.y)));
                }
                viewportTarget_.draw(scene, view);
                if (ImGui::IsItemVisible())
                {
                    viewportDrawList = ImGui::GetWindowDrawList();
                    frame = {textureWidth, textureHeight, ImGui::IsWindowDocked(), false, skinningMs};
                }
            }
            else
            {
                frame.renderTargetFailed = true;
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
            return frame;
        }
    }
    return {0, 0, false, frame.renderTargetFailed};
}
