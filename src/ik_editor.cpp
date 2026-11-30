#include "ik_editor.hpp"
#include "scene.hpp"

#include <imgui_internal.h>
#include <ImGuizmo.h>
#include <glm/gtc/type_ptr.hpp>

#include <cmath>

namespace
{
const TwoBoneChain* selectedChain(const Scene& scene)
{
    const auto selected = scene.selectedBone();
    const TwoBoneChain* match = nullptr;
    for (const auto& chain : scene.ikChains())
    {
        if (selected == chain.end)
        {
            return &chain;
        }
        if (!match && (selected == chain.root || selected == chain.joint))
        {
            match = &chain;
        }
    }
    return match;
}

std::optional<ImVec2> screenPoint(const glm::mat4& viewProjection, const glm::vec3& point,
    const ImVec2& origin, const ImVec2& size)
{
    const auto clip = viewProjection * glm::vec4(point, 1.0f);
    if (!(clip.w > 0.0f && clip.z >= -clip.w && clip.z <= clip.w))
    {
        return std::nullopt;
    }
    return ImVec2(origin.x + size.x * (0.5f + 0.5f * clip.x / clip.w),
        origin.y + size.y * (0.5f - 0.5f * clip.y / clip.w));
}

glm::vec3 dragInCameraPlane(const glm::mat4& viewProjection, const glm::vec3& start,
    const ImVec2& size, const ImVec2& cursorStart, const ImVec2& cursor)
{
    const auto clip = viewProjection * glm::vec4(start, 1.0f);
    // O deslocamento em unidades do ImGui vira NDC na profundidade inicial do controle.
    const glm::vec4 shifted = clip + glm::vec4(
        2.0f * (cursor.x - cursorStart.x) / size.x * clip.w,
        -2.0f * (cursor.y - cursorStart.y) / size.y * clip.w, 0.0f, 0.0f);
    const auto world = glm::inverse(viewProjection) * shifted;
    return glm::vec3(world) / world.w;
}
}

void IkEditor::drawModeControls(bool busy)
{
    ImGui::BeginDisabled(busy);
    ImGui::SameLine();
    if (ImGui::RadioButton("FK", !enabled_))
    {
        enabled_ = false;
        choosingBone_ = false;
    }
    ImGui::SameLine();
    if (ImGui::RadioButton("IK", enabled_))
    {
        enabled_ = true;
    }
    ImGui::EndDisabled();
}

void IkEditor::drawChainControls(Scene& scene)
{
    ImGui::BeginDisabled(scene.poseHistory()->active());
    if (choosingBone_)
    {
        constexpr const char* instructions[] = {"Escolha a raiz na hierarquia.",
            "Escolha a articulação na hierarquia.", "Escolha a extremidade na hierarquia."};
        ImGui::TextWrapped("%s", instructions[chainDraft_.size()]);
        if (ImGui::Button("Cancelar configuração"))
        {
            choosingBone_ = false;
        }
    }
    else if (ImGui::Button("Configurar cadeia IK"))
    {
        chainDraft_.clear();
        diagnostic_.clear();
        choosingBone_ = true;
    }
    if (!choosingBone_)
    {
        if (const auto* chain = selectedChain(scene))
        {
            const auto& skeleton = scene.document()->skeleton;
            for (const auto& node : skeleton.nodes())
            {
                if (node.id == chain->end)
                {
                    ImGui::TextWrapped("Extremidade: %s", node.name.c_str());
                    break;
                }
            }
            if (!TwoBoneGesture::fromPose(skeleton, *chain))
            {
                ImGui::TextWrapped("A cadeia precisa de segmentos com comprimento e bases invertíveis.");
            }
            if (ImGui::Button("Remover cadeia"))
            {
                scene.removeIkChain(chain->end);
            }
        }
        ImGui::TextWrapped("W: arraste a extremidade, um eixo do alvo ou o controle de dobra laranja.");
    }
    if (!diagnostic_.empty())
    {
        ImGui::TextWrapped("%s", diagnostic_.c_str());
    }
    ImGui::EndDisabled();
}

void IkEditor::chooseBone(Scene& scene, SkeletonNodeId bone)
{
    chainDraft_.push_back(bone);
    if (chainDraft_.size() == 3)
    {
        const TwoBoneChain chain{chainDraft_[0], chainDraft_[1], chainDraft_[2]};
        choosingBone_ = false;
        if (scene.configureIkChain(chain))
        {
            scene.selectBone(chain.end);
        }
        else
        {
            diagnostic_ = "Escolha uma raiz, sua articulação filha e a extremidade filha dessa articulação.";
        }
    }
}

void IkEditor::beginDrag(Scene& scene, const TwoBoneChain& chain, const TwoBoneGesture& reference, Handle handle)
{
    if (scene.poseHistory()->begin())
    {
        scene.selectBone(chain.end);
        const ImGuiID id = ImGui::GetID("##IkDrag");
        const auto pole = scene.poseHistory()->ikPole(chain).value_or(reference.pole());
        drag_ = Drag{chain, reference, handle, ImGui::GetIO().MousePos, reference.end(), pole, pole,
            scene.document()->skeleton.poseGlobal(chain.end), id};
        // A viewport flutuante não pode iniciar um arraste de janela no meio do gesto.
        ImGui::SetActiveID(id, ImGui::GetCurrentWindow());
    }
}

void IkEditor::resetDrag()
{
    if (drag_)
    {
        if (drag_->handle == Handle::Axes)
        {
            ImGuizmo::Enable(false);
        }
        if (ImGui::GetActiveID() == drag_->mouseId)
        {
            ImGui::ClearActiveID();
        }
        drag_.reset();
    }
}

void IkEditor::preview(Scene& scene) const
{
    auto& history = *scene.poseHistory();
    if (drag_->target == drag_->reference.end() && drag_->pole == drag_->poleStart)
    {
        // Voltar ao ponto inicial restaura a pose exata, sem criar uma ação.
        history.cancel();
        history.begin();
        return;
    }
    if (const auto solution = drag_->reference.solve(drag_->target, drag_->pole))
    {
        history.preview(drag_->chain.root, (*solution)[0]);
        history.preview(drag_->chain.joint, (*solution)[1]);
        history.preview(drag_->chain.end, (*solution)[2]);
        history.previewIkPole(drag_->chain, drag_->pole);
    }
}

bool IkEditor::drawViewport(Scene& scene, const glm::mat4& view, const glm::mat4& projection,
    const ImVec2& origin, const ImVec2& size, bool imageHovered, bool cameraOwnsMouse, bool moveTool,
    bool globalAxes)
{
    const auto& io = ImGui::GetIO();
    const bool modal = ImGui::GetTopMostPopupModal() != nullptr;
    const auto* chain = selectedChain(scene);
    if (drag_ && (!moveTool || !chain || scene.selectedBone() != drag_->chain.end ||
        cameraOwnsMouse || io.AppFocusLost || modal))
    {
        scene.poseHistory()->cancel();
        resetDrag();
    }
    if (choosingBone_)
    {
        return false;
    }

    const auto& skeleton = scene.document()->skeleton;
    const auto reference = chain && !drag_ ? TwoBoneGesture::fromPose(skeleton, *chain) : std::nullopt;
    const auto idlePole = reference ? scene.poseHistory()->ikPole(*chain).value_or(reference->pole()) : glm::vec3(0);
    const bool canStart = moveTool && imageHovered && !cameraOwnsMouse && !io.AppFocusLost && !modal &&
        !scene.poseHistory()->active();
    const auto viewProjection = projection * view;
    constexpr float markerRadius = 7.0f;
    constexpr ImU32 endColor = IM_COL32(101, 218, 242, 255);
    constexpr ImU32 poleColor = IM_COL32(255, 169, 75, 255);
    const TwoBoneChain* hitChain = nullptr;
    Handle hitHandle = Handle::End;
    float hitDistance = markerRadius * markerRadius;
    const auto testHit = [&](const ImVec2& point, const TwoBoneChain& candidate, Handle handle) {
        const float distance = ImLengthSqr(ImVec2(point.x - io.MousePos.x, point.y - io.MousePos.y));
        if (canStart && distance < hitDistance)
        {
            hitDistance = distance;
            hitChain = &candidate;
            hitHandle = handle;
        }
    };
    auto* drawList = ImGui::GetWindowDrawList();
    const ImVec2 viewportMax(origin.x + size.x, origin.y + size.y);
    drawList->PushClipRect(origin, viewportMax, true);
    if (canStart)
    {
        for (const auto& candidate : scene.ikChains())
        {
            if (const auto point = screenPoint(viewProjection, glm::vec3(skeleton.poseGlobal(candidate.end)[3]),
                origin, size))
            {
                testHit(*point, candidate, Handle::End);
            }
        }
        if (reference)
        {
            if (const auto point = screenPoint(viewProjection, idlePole, origin, size))
            {
                testHit(*point, *chain, Handle::Pole);
            }
        }
    }

    bool consumedMouse = dragging() || hitChain;
    if (hitChain && ImGui::IsMouseClicked(ImGuiMouseButton_Left))
    {
        if (const auto hitReference = TwoBoneGesture::fromPose(skeleton, *hitChain))
        {
            beginDrag(scene, *hitChain, *hitReference, hitHandle);
        }
    }
    if (drag_ && drag_->handle != Handle::Axes && ImGui::IsMousePosValid() &&
        (io.MouseDelta.x != 0.0f || io.MouseDelta.y != 0.0f))
    {
        const bool movingPole = drag_->handle == Handle::Pole;
        auto& position = movingPole ? drag_->pole : drag_->target;
        const auto start = movingPole ? drag_->poleStart : drag_->reference.end();
        const auto moved = io.MousePos.x == drag_->cursorStart.x && io.MousePos.y == drag_->cursorStart.y ?
            start : dragInCameraPlane(viewProjection, start, size, drag_->cursorStart, io.MousePos);
        if (moved != position)
        {
            position = moved;
            preview(scene);
        }
    }
    if (moveTool && (reference || (drag_ && drag_->handle == Handle::Axes)))
    {
        const auto goal = drag_ ? drag_->target : reference->end();
        if ((viewProjection * glm::vec4(goal, 1.0f)).z >= 0.001f)
        {
            auto gizmo = drag_ ? drag_->axesStart : skeleton.poseGlobal(chain->end);
            const float determinant = glm::determinant(glm::mat3(gizmo));
            if (!std::isfinite(determinant) || determinant == 0.0f)
            {
                gizmo = glm::mat4(1.0f);
            }
            gizmo[3] = glm::vec4(goal, 1.0f);
            ImGuizmo::SetDrawlist(drawList);
            ImGuizmo::SetRect(origin.x, origin.y, size.x, size.y);
            ImGuizmo::SetAxisMask(false, false, false);
            ImGuizmo::Enable(dragging() || (canStart && !hitChain));
            const bool changed = ImGuizmo::Manipulate(glm::value_ptr(view), glm::value_ptr(projection),
                ImGuizmo::TRANSLATE, globalAxes ? ImGuizmo::WORLD : ImGuizmo::LOCAL, glm::value_ptr(gizmo));
            if (!drag_ && ImGuizmo::IsUsing())
            {
                beginDrag(scene, *chain, *reference, Handle::Axes);
            }
            if (drag_ && changed)
            {
                drag_->target = glm::vec3(gizmo[3]);
                preview(scene);
            }
            consumedMouse |= dragging() || (canStart && ImGuizmo::IsOver(ImGuizmo::TRANSLATE));
        }
    }
    // Os controles são projetados depois da prévia, com a mesma pose do desenho da cena.
    for (const auto& candidate : scene.ikChains())
    {
        if (const auto point = screenPoint(viewProjection, glm::vec3(skeleton.poseGlobal(candidate.end)[3]),
            origin, size))
        {
            drawList->AddCircle(*point, 5.0f, endColor, 0, 2.0f);
        }
    }
    if (reference || drag_)
    {
        const auto& activeChain = drag_ ? drag_->chain : *chain;
        const auto pole = drag_ ? drag_->pole : idlePole;
        if (const auto point = screenPoint(viewProjection, pole, origin, size))
        {
            if (const auto joint = screenPoint(viewProjection, glm::vec3(skeleton.poseGlobal(activeChain.joint)[3]),
                origin, size))
            {
                drawList->AddLine(*joint, *point, poleColor);
            }
            drawList->AddQuadFilled({point->x, point->y - 6}, {point->x + 6, point->y},
                {point->x, point->y + 6}, {point->x - 6, point->y}, poleColor);
        }
    }
    drawList->PopClipRect();
    if (drag_)
    {
        ImGui::KeepAliveID(drag_->mouseId);
        if (!ImGui::IsMouseDown(ImGuiMouseButton_Left))
        {
            scene.poseHistory()->commit();
            resetDrag();
        }
    }
    return consumedMouse;
}
