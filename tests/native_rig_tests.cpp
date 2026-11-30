#include "native_rig.hpp"
#include "rig_document.hpp"

#include <glm/geometric.hpp>

#include <cmath>
#include <iostream>
#include <stdexcept>

namespace
{
void expectPosition(const glm::vec3& actual, const glm::vec3& expected)
{
    const float error = glm::length(actual - expected);
    if (!std::isfinite(error) || error > 0.0001f)
    {
        throw std::runtime_error("Unexpected native rig position");
    }
}

void checkNativeRig()
{
    NativeRig rig;
    const auto arm = rig.addBone(std::nullopt);
    const auto forearm = rig.addBone(arm);
    const auto hand = rig.addBone(forearm);
    rig.bone(hand).name = "Mão";
    rig.bone(forearm).local.translation = {1.0f, 0.0f, 0.0f};
    rig.bone(forearm).local.rotationDegrees = {0.0f, 0.0f, 90.0f};
    rig.bone(hand).local.translation = {1.0f, 0.0f, 0.0f};
    rig.attachments.push_back({hand, AttachmentShape::Blade, {0.5f, 0, 0}, {1.0f, 0.3f, 0.2f}});
    const auto document = buildNativeDocument(rig);
    const auto& blade = document.meshes.at(0);
    if (blade.node != hand || blade.skin || document.native->bone(hand).name != "Mão")
    {
        throw std::runtime_error("Unexpected rigid attachment or bone name");
    }
    const auto& handGlobal = document.skeleton.poseGlobal(hand);
    expectPosition(glm::vec3(handGlobal[3]), {1, 2, 0});
    const auto tip = glm::vec3(handGlobal * glm::vec4(1, 0, 0, 1));
    expectPosition(tip, {1, 3, 0});

    rig.bone(hand).parent = arm;
    const auto reparented = buildNativeDocument(rig);
    expectPosition(glm::vec3(reparented.skeleton.poseLocal(hand)[3]), {1, 0, 0});
    expectPosition(glm::vec3(reparented.skeleton.poseGlobal(hand)[3]), {1, 1, 0});

    rig.bone(arm).parent = forearm;
    try
    {
        buildNativeDocument(rig);
    }
    catch (const std::invalid_argument&)
    {
        return;
    }
    throw std::runtime_error("Native rig accepted a cycle");
}
}

int main()
{
    try
    {
        checkNativeRig();
        const auto preset = buildNativeDocument(armWithSword());
        if (preset.skeleton.nodes().size() != 3 || preset.meshes.size() != 5 ||
            buildNativeDocument(NativeRig{}).skeleton.nodes().size() != 0)
        {
            throw std::runtime_error("Unexpected native rig presets");
        }
    }
    catch (const std::exception& error)
    {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
