#include "native_editor.hpp"
#include "scene.hpp"

#include <imgui.h>
#include <glm/gtc/type_ptr.hpp>

#include <array>
#include <cstdio>
#include <utility>

namespace
{
constexpr std::array<AttachmentShape, 3> shapes{AttachmentShape::Block, AttachmentShape::Blade, AttachmentShape::Capsule};

void parentChoice(const char* name, std::optional<SkeletonNodeId> candidate, std::optional<SkeletonNodeId>& parent)
{
    const bool selected = candidate == parent;
    if (ImGui::Selectable(name, selected))
    {
        parent = candidate;
    }
    if (selected)
    {
        ImGui::SetItemDefaultFocus();
    }
}
}

void NativeEditor::draw(Scene& scene)
{
    const auto* document = scene.document();
    if (!document || !document->native)
    {
        editingBone_.reset();
        diagnostic_.clear();
        return;
    }
    const auto& rig = *document->native;
    if (ImGui::Begin("Rig nativo"))
    {
        const auto selected = scene.selectedBone();
        if (ImGui::Button(selected ? "Adicionar filho" : "Adicionar osso"))
        {
            NativeRig draft = rig;
            const auto bone = draft.addBone(selected);
            scene.setNativeRig(std::move(draft), bone, diagnostic_);
        }
        else if (selected)
        {
            drawBone(scene, rig, *selected);
        }
        else
        {
            ImGui::TextWrapped("Selecione um osso na hierarquia ou na viewport.");
        }
        if (!diagnostic_.empty())
        {
            ImGui::TextWrapped("%s", diagnostic_.c_str());
        }
    }
    ImGui::End();
}

void NativeEditor::drawBone(Scene& scene, const NativeRig& rig, SkeletonNodeId selected)
{
    if (editingBone_ != selected || editingDocument_ != scene.documentRevision())
    {
        const auto& bone = rig.bone(selected);
        std::snprintf(name_.data(), name_.size(), "%s", bone.name.c_str());
        parent_ = bone.parent;
        local_ = bone.local;
        editingBone_ = selected;
        editingDocument_ = scene.documentRevision();
        diagnostic_.clear();
    }

    ImGui::SeparatorText("Osso");
    ImGui::InputText("Nome", name_.data(), name_.size());
    const char* parentLabel = parent_ ? rig.bone(*parent_).name.c_str() : "Sem pai";
    if (ImGui::BeginCombo("Pai", parentLabel))
    {
        parentChoice("Sem pai", std::nullopt, parent_);
        for (const auto& bone : rig.bones)
        {
            if (bone.id != selected)
            {
                ImGui::PushID(static_cast<int>(bone.id));
                parentChoice(bone.name.c_str(), bone.id, parent_);
                ImGui::PopID();
            }
        }
        ImGui::EndCombo();
    }
    ImGui::InputFloat3("Posição", glm::value_ptr(local_.translation));
    ImGui::InputFloat3("Rotação (°)", glm::value_ptr(local_.rotationDegrees));
    ImGui::InputFloat3("Escala", glm::value_ptr(local_.scale));
    if (ImGui::Button("Aplicar"))
    {
        NativeRig draft = rig;
        auto& bone = draft.bone(selected);
        bone.name = name_.data();
        bone.parent = parent_;
        bone.local = local_;
        if (scene.setNativeRig(std::move(draft), selected, diagnostic_))
        {
            return;
        }
    }

    ImGui::SeparatorText("Peças rígidas");
    for (const auto& attachment : rig.attachments)
    {
        if (attachment.bone == selected)
        {
            ImGui::BulletText("%s", attachmentShapeName(attachment.shape));
        }
    }
    if (ImGui::BeginCombo("Forma", attachmentShapeName(shape_)))
    {
        for (const auto shape : shapes)
        {
            if (ImGui::Selectable(attachmentShapeName(shape), shape == shape_))
            {
                shape_ = shape;
            }
        }
        ImGui::EndCombo();
    }
    ImGui::InputFloat3("Deslocamento", glm::value_ptr(offset_));
    ImGui::InputFloat3("Dimensões", glm::value_ptr(size_));
    if (ImGui::Button("Anexar"))
    {
        NativeRig draft = rig;
        draft.attachments.push_back({selected, shape_, offset_, size_});
        scene.setNativeRig(std::move(draft), selected, diagnostic_);
    }
}
