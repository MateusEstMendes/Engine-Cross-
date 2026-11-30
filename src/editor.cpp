#include "editor.hpp"
#include "scene.hpp"

#include <SDL3/SDL.h>
#include <imgui.h>
#include <imgui_internal.h>
#include <backends/imgui_impl_opengl2.h>
#include <backends/imgui_impl_sdl3.h>
#include <ImGuizmo.h>
#include <glm/gtc/type_ptr.hpp>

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

}

void Editor::drawHierarchy(Scene& scene)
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
            const bool choosing = scene.poseHistory() && poseDragDocument_ == scene.documentRevision() &&
                ikEditor_.choosingBone();
            if (scene.isBone(node.id) || choosing)
            {
                ImGui::PushID(static_cast<int>(node.id));
                if (ImGui::Selectable(node.name.c_str(), scene.selectedBone() == node.id))
                {
                    if (choosing)
                    {
                        ikEditor_.chooseBone(scene, node.id);
                    }
                    else
                    {
                        scene.selectBone(node.id);
                    }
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

namespace
{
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
    resetPoseGizmo();
    if (poseDragItem_ != 0 && ImGui::GetActiveID() == poseDragItem_)
    {
        ImGui::ClearActiveID();
    }
    poseDragItem_ = 0;
}

void Editor::resetPoseGizmo()
{
    ikEditor_.resetDrag();
    if (gizmoBone_)
    {
        ImGuizmo::Enable(false);
        gizmoBone_.reset();
        if (ImGui::GetActiveID() == gizmoMouseId_)
        {
            ImGui::ClearActiveID();
        }
        gizmoMouseId_ = 0;
    }
}

void Editor::drawPoseToolsMenu(Scene& scene)
{
    auto& tools = *scene.poseTools();
    if (ImGui::BeginMenuBar())
    {
        if (ImGui::BeginMenu("Utilitários", !scene.poseHistory()->active()))
        {
            if (ImGui::MenuItem("Reset Pose")) tools.reset();
            if (ImGui::MenuItem("Copiar Pose")) tools.copy();
            if (ImGui::MenuItem("Colar Pose", nullptr, false, tools.canPaste())) tools.paste();
            if (ImGui::BeginMenu("Espelhar", !tools.pairs().empty()))
            {
                if (ImGui::MenuItem("L para R")) tools.mirror(MirrorDirection::LeftToRight);
                if (ImGui::MenuItem("R para L")) tools.mirror(MirrorDirection::RightToLeft);
                if (ImGui::MenuItem("Trocar lados")) tools.mirror(MirrorDirection::Swap);
                ImGui::EndMenu();
            }
            if (ImGui::MenuItem("Pares de espelhamento"))
            {
                showMirrorPairs_ = true;
                ImGui::SetWindowFocus("Pares de espelhamento");
            }
            ImGui::EndMenu();
        }
        ImGui::EndMenuBar();
    }
}

void Editor::drawMirrorPairs(Scene& scene)
{
    if (!showMirrorPairs_)
    {
        return;
    }
    ImGui::SetNextWindowSize(ImVec2(390, 340), ImGuiCond_FirstUseEver);
    if (ImGui::Begin("Pares de espelhamento", &showMirrorPairs_))
    {
        auto& tools = *scene.poseTools();
        const auto& nodes = scene.document()->skeleton.nodes();
        std::unordered_map<SkeletonNodeId, std::string> labels;
        std::vector<SkeletonNodeId> bones;
        for (const auto& node : nodes)
        {
            labels.emplace(node.id, node.name + " (ID " + std::to_string(node.id) + ")");
            if (scene.isBone(node.id))
            {
                bones.push_back(node.id);
            }
        }
        const auto drawChoice = [&](const char* label, std::optional<SkeletonNodeId>& selected) {
            if (ImGui::BeginCombo(label, selected ? labels.at(*selected).c_str() : "Selecione um osso"))
            {
                for (const auto id : bones)
                {
                    ImGui::PushID(static_cast<int>(id));
                    if (ImGui::Selectable(labels.at(id).c_str(), selected == id)) selected = id;
                    ImGui::PopID();
                }
                ImGui::EndCombo();
            }
        };
        ImGui::BeginDisabled(scene.poseHistory()->active());
        drawChoice("Esquerda (L)", mirrorLeft_);
        drawChoice("Direita (R)", mirrorRight_);
        ImGui::BeginDisabled(!mirrorLeft_ || !mirrorRight_);
        if (ImGui::Button("Registrar par"))
        {
            mirrorPairRejected_ = !tools.addPair({*mirrorLeft_, *mirrorRight_});
        }
        ImGui::EndDisabled();
        if (mirrorPairRejected_)
        {
            ImGui::TextWrapped("Escolha dois ossos distintos, livres e com bases de repouso invertíveis.");
        }
        const auto drawPair = [&](MirrorPair pair, const char* action) {
            ImGui::PushID(static_cast<int>(pair.left));
            const bool clicked = ImGui::SmallButton(action);
            ImGui::SameLine();
            ImGui::TextWrapped("%s / %s", labels.at(pair.left).c_str(), labels.at(pair.right).c_str());
            ImGui::PopID();
            return clicked;
        };
        ImGui::SeparatorText("Pares registrados");
        std::optional<MirrorPair> removed;
        for (const auto pair : tools.pairs())
        {
            if (drawPair(pair, "Remover")) removed = pair;
        }
        if (removed)
        {
            tools.removePair(*removed);
            mirrorPairRejected_ = false;
        }
        ImGui::SeparatorText("Sugestões por nome");
        for (const auto pair : tools.suggestPairs(bones))
        {
            if (drawPair(pair, "Confirmar"))
            {
                mirrorPairRejected_ = !tools.addPair(pair);
            }
        }
        ImGui::EndDisabled();
    }
    ImGui::End();
}

void Editor::drawPoseControls(Scene& scene)
{
    auto* history = scene.poseHistory();
    if (poseDragDocument_ != scene.documentRevision() || !history)
    {
        resetPoseGizmo();
        ikEditor_ = {};
        if (poseDragItem_ != 0 && ImGui::GetActiveID() == poseDragItem_)
        {
            ImGui::ClearActiveID();
        }
        poseDragItem_ = 0;
        if (poseDragDocument_ != scene.documentRevision())
        {
            showMirrorPairs_ = false;
            mirrorLeft_.reset();
            mirrorRight_.reset();
            mirrorPairRejected_ = false;
        }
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
        if (!history->active() && !rightButtonDown_ && !ImGui::IsAnyItemActive() &&
            !io.KeyCtrl && !io.KeyAlt && !io.KeySuper && !io.KeyShift)
        {
            constexpr ImGuiKey keys[] = {ImGuiKey_Q, ImGuiKey_W, ImGuiKey_E, ImGuiKey_R};
            const int toolCount = ikEditor_.enabled() ? 2 : 4;
            for (int index = 0; index < toolCount; ++index)
            {
                if (ImGui::IsKeyPressed(keys[index], false))
                {
                    poseTool_ = static_cast<PoseTool>(index);
                }
            }
        }
    }

    bool dragItemVisible = false;
    if (ImGui::Begin("Pose", nullptr, ImGuiWindowFlags_MenuBar))
    {
        drawPoseToolsMenu(scene);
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

        ikEditor_.drawModeControls(history->active());
        const auto bone = scene.selectedBone();
        const bool connectedFkBone = bone && !ikEditor_.enabled() && !scene.canTranslateFk(*bone);
        if (ikEditor_.enabled())
        {
            ikEditor_.drawChainControls(scene);
        }
        else if (bone)
        {
            auto local = scene.document()->skeleton.poseLocal(*bone);
            ImGui::PushID(static_cast<int>(*bone));
            ImGui::TextUnformatted("Translação local");
            ImGui::BeginDisabled(connectedFkBone);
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
            ImGui::EndDisabled();
            ImGui::PopID();
            if (connectedFkBone)
            {
                ImGui::TextWrapped("Junta conectada. Gire em FK ou puxe a mão em IK.");
            }
        }
        else
        {
            ImGui::TextUnformatted("Selecione um osso na hierarquia ou na viewport.");
        }
        ImGui::BeginDisabled(history->active());
        const char* tools[] = {"Q Selecionar", "W Mover", "E Rotacionar", "R Escalar"};
        for (int index = 0; index < 4; ++index)
        {
            const auto tool = static_cast<PoseTool>(index);
            ImGui::BeginDisabled((ikEditor_.enabled() && index >= 2) ||
                (connectedFkBone && tool == PoseTool::Move));
            if (ImGui::RadioButton(tools[index], poseTool_ == tool))
            {
                poseTool_ = tool;
            }
            ImGui::EndDisabled();
        }
        if (poseTool_ != PoseTool::Select && ImGui::RadioButton("Local", !globalPoseAxes_))
        {
            globalPoseAxes_ = false;
        }
        if (poseTool_ != PoseTool::Select)
        {
            ImGui::SameLine();
            if (ImGui::RadioButton(poseTool_ == PoseTool::Scale ? "Global (uniforme)" : "Global", globalPoseAxes_))
            {
                globalPoseAxes_ = true;
            }
        }
        ImGui::EndDisabled();
    }
    ImGui::End();
    drawMirrorPairs(scene);
    if (poseDragItem_ != 0 && (!dragItemVisible || io.AppFocusLost))
    {
        cancelPoseDrag(*history);
    }
}

bool Editor::drawPoseGizmo(Scene& scene, const glm::mat4& view, const glm::mat4& projection,
    const ImVec2& origin, const ImVec2& size, bool imageHovered)
{
    auto* history = scene.poseHistory();
    if (!history)
    {
        return false;
    }
    const auto bone = scene.selectedBone();
    const auto& io = ImGui::GetIO();
    // O botão direito pertence à câmera, inclusive durante um gesto de pose.
    const bool cameraOwnsMouse = rightButtonDown_ || camera_.isCaptured();
    if (gizmoBone_ && (gizmoBone_ != bone || cameraOwnsMouse || io.AppFocusLost ||
        ImGui::GetTopMostPopupModal()))
    {
        cancelPoseDrag(*history);
    }
    if (ikEditor_.enabled())
    {
        return ikEditor_.drawViewport(scene, view, projection, origin, size, imageHovered, cameraOwnsMouse,
            poseTool_ == PoseTool::Move, globalPoseAxes_);
    }
    if (!bone || poseTool_ == PoseTool::Select || (poseTool_ == PoseTool::Move && !scene.canTranslateFk(*bone)))
    {
        return false;
    }

    const auto& skeleton = scene.document()->skeleton;
    const auto& world = skeleton.poseGlobal(*bone);
    const float determinant = glm::determinant(glm::mat3(world));
    // Evita a inversão de uma base singular e o recorte interno do ImGuizmo atrás da câmera.
    if (!std::isfinite(determinant) || determinant == 0.0f || (projection * view * world[3]).z < 0.001f)
    {
        if (gizmoBone_)
        {
            cancelPoseDrag(*history);
        }
        return false;
    }

    const bool scaling = poseTool_ == PoseTool::Scale;
    const bool uniform = scaling && globalPoseAxes_;
    const auto operation = scaling ? ImGuizmo::SCALE :
        (poseTool_ == PoseTool::Move ? ImGuizmo::TRANSLATE : ImGuizmo::ROTATE);
    const auto mode = globalPoseAxes_ ? ImGuizmo::WORLD : ImGuizmo::LOCAL;
    const bool canStart = imageHovered && !cameraOwnsMouse && !history->active();
    const bool wasDragging = gizmoBone_.has_value();
    auto editedWorld = scaling && wasDragging ? gizmoScaleStartWorld_ : world;
    glm::mat4 scaleDelta{1.0f};
    ImGuizmo::SetDrawlist();
    // A projeção usa pixels do framebuffer, mas ImGuizmo recebe o retângulo em unidades do ImGui.
    ImGuizmo::SetRect(origin.x, origin.y, size.x, size.y);
    ImGuizmo::SetAxisMask(uniform, uniform, uniform);
    ImGuizmo::Enable(wasDragging || canStart);
    const bool changed = ImGuizmo::Manipulate(glm::value_ptr(view), glm::value_ptr(projection),
        operation, mode, glm::value_ptr(editedWorld), scaling ? glm::value_ptr(scaleDelta) : nullptr);
    if (!wasDragging && ImGuizmo::IsUsing() && history->begin())
    {
        gizmoBone_ = bone;
        if (scaling)
        {
            gizmoScaleStartWorld_ = world;
            gizmoScaleStartLocal_ = skeleton.poseLocal(*bone);
        }
        // Mantém o arraste no gizmo para que o ImGui não mova a janela flutuante.
        gizmoMouseId_ = ImGui::GetID("##PoseGizmo");
        ImGui::SetActiveID(gizmoMouseId_, ImGui::GetCurrentWindow());
    }
    if (gizmoBone_)
    {
        ImGui::KeepAliveID(gizmoMouseId_);
    }
    const bool consumedMouse = gizmoBone_.has_value() || (canStart && ImGuizmo::IsOver(operation));
    if (gizmoBone_ && changed)
    {
        auto local = skeleton.poseLocal(*bone);
        if (scaling)
        {
            // Aplica a razão nos eixos do osso e preserva a base local sob pais escalados.
            local = gizmoScaleStartLocal_;
            for (int axis = 0; axis < 3; ++axis)
            {
                const int sourceAxis = uniform ? 0 : axis;
                local[axis] *= scaleDelta[sourceAxis][sourceAxis];
            }
        }
        else
        {
            const auto parent = skeleton.parent(*bone);
            const auto editedLocal = parent ? glm::inverse(skeleton.poseGlobal(*parent)) * editedWorld : editedWorld;
            if (poseTool_ == PoseTool::Move)
            {
                local[3] = editedLocal[3];
            }
            else
            {
                for (int axis = 0; axis < 3; ++axis)
                {
                    local[axis] = editedLocal[axis];
                }
            }
        }
        history->preview(*bone, local);
    }
    if (gizmoBone_ && !ImGui::IsMouseDown(ImGuiMouseButton_Left))
    {
        history->commit();
        resetPoseGizmo();
    }
    return consumedMouse;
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

    ImGui::SetNextWindowDockID(dockspace, ImGuiCond_FirstUseEver);
    ImDrawList* viewportDrawList = nullptr;
    EditorFrame frame;
    glm::mat4 view{1.0f};
    std::optional<glm::vec2> pickCursor;
    float pickRadius = 0.0f;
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
                const bool sceneHovered = ImGui::IsItemHovered(
                    gizmoBone_ || ikEditor_.dragging() ?
                        ImGuiHoveredFlags_AllowWhenBlockedByActiveItem : ImGuiHoveredFlags_None);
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
                view = camera_.viewMatrix();
                if (ImGui::IsItemVisible())
                {
                    viewportDrawList = ImGui::GetWindowDrawList();
                    frame = {textureWidth, textureHeight, ImGui::IsWindowDocked()};
                    const ImVec2 origin = ImGui::GetItemRectMin();
                    const bool gizmoOwnsMouse = drawPoseGizmo(scene, view, sceneProjection(textureWidth, textureHeight),
                        origin, available, sceneHovered);
                    // O gizmo tem prioridade sobre a seleção por clique na imagem.
                    if (!gizmoOwnsMouse && sceneHovered && !rightButtonDown_ && !camera_.isCaptured() &&
                        ImGui::IsMouseClicked(ImGuiMouseButton_Left))
                    {
                        const ImVec2 mouse = ImGui::GetIO().MousePos;
                        const glm::vec2 pixels(textureWidth, textureHeight);
                        const glm::vec2 ratio = pixels / glm::vec2(available.x, available.y);
                        pickCursor = glm::vec2(mouse.x - origin.x, mouse.y - origin.y) * ratio;
                        pickRadius = 8.0f * std::max(ratio.x, ratio.y);
                    }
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

    if (!viewportDrawList && (gizmoBone_ || ikEditor_.dragging()))
    {
        cancelPoseDrag(*scene.poseHistory());
    }
    // A prévia do gizmo entra no skinning, nos contornos e na renderização deste frame.
    frame.skinningMs = scene.updateGeometry();
    scene.updateBoneWires();
    if (viewportDrawList)
    {
        if (pickCursor && !scene.boneWires().empty())
        {
            const glm::vec2 pixels(frame.viewportWidth, frame.viewportHeight);
            scene.selectBone(pickBone(scene.boneWires(), sceneViewProjection(view, frame.viewportWidth,
                frame.viewportHeight), *pickCursor, pixels, pickRadius));
        }
        viewportTarget_.draw(scene, view);
    }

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
