#include "rig_document.hpp"
#include "bone_overlay.hpp"
#include "skinning.hpp"

#include <glm/geometric.hpp>

#include <cmath>
#include <iostream>
#include <stdexcept>

namespace
{
void expectNear(float actual, float expected)
{
    if (!std::isfinite(actual) || std::abs(actual - expected) > 0.0001f)
    {
        throw std::runtime_error("Unexpected animation sample");
    }
}

void checkAnimation(RigDocument& document)
{
    if (document.clips.size() != 3 || document.clips.front().name != "Flexão")
    {
        throw std::runtime_error("Expected three clips");
    }
    auto& skeleton = document.skeleton;
    AnimationPlayer player(skeleton, document.clips);
    expectNear(skeleton.poseLocal(3)[0].x, 1.0f);
    player.seek(0.5f);
    expectNear(skeleton.poseLocal(3)[0].x, std::cos(0.55f));
    player.seek(1.0f);
    expectNear(skeleton.poseLocal(3)[0].x, std::cos(1.1f));
    player.seek(2.0f);
    expectNear(skeleton.poseLocal(3)[0].x, 1.0f);
    player.seek(1.0f);
    player.select(1);
    expectNear(skeleton.poseLocal(3)[0].x, 1.0f);
    player.seek(0.99f);
    expectNear(skeleton.poseGlobal(3)[3].y, 0.8f);
    player.seek(1.0f);
    expectNear(skeleton.poseGlobal(3)[3].y, 1.3f);
    player.select(2);
    expectNear(skeleton.poseGlobal(3)[3].y, 0.8f);
    player.seek(1.5f);
    expectNear(skeleton.poseLocal(2)[0].x, 1.25f);
    player.play();
    player.update(1.0f);
    expectNear(player.time(), 0.5f);
    player.looping = false;
    player.update(3.0f);
    expectNear(player.time(), 2.0f);
    expectNear(skeleton.poseLocal(2)[0].x, 1.5f);
    if (player.playing())
    {
        throw std::runtime_error("Non-looping clip did not pause at the end");
    }
}

void checkSkinning(RigDocument& document)
{
    auto& skeleton = document.skeleton;
    AnimationPlayer player(skeleton, document.clips);
    player.seek(1.0f);
    SkinPalette palette;
    buildSkinPalette(skeleton, document.skins[0], palette);
    const auto& mesh = document.meshes[0];
    std::vector<RigVertex> scalar;
    std::vector<RigVertex> simd;
    skinVertices(mesh, palette, scalar, SkinningPath::Scalar);
    skinVertices(mesh, palette, simd, SkinningPath::Sse2);
    for (std::size_t index = 0; index < mesh.vertices.size(); ++index)
    {
        expectNear(glm::length(scalar[index].position - simd[index].position), 0.0f);
        expectNear(glm::length(scalar[index].normal - simd[index].normal), 0.0f);
    }
    expectNear(simd.front().position.y, 0.8f);
    constexpr float angle = 1.1f;
    expectNear(simd.back().position.x, 1.5f + 1.5f * std::cos(angle));
    expectNear(simd.back().position.y, 0.8f + 1.5f * std::sin(angle));
    expectNear(simd.back().normal.x, -std::sin(angle));
    const float middleX = mesh.vertices[25].position.x;
    const float handWeight = middleX - 1.0f;
    expectNear(simd[25].position.y, 0.8f + handWeight * (middleX - 1.5f) * std::sin(angle));

    const auto& hand = skeleton.poseGlobal(3);
    const glm::vec3 hilt(hand * glm::vec4(0, 0, 0, 1));
    const glm::vec3 tip(hand * glm::vec4(1, 0, 0, 1));
    expectNear(glm::length(tip - hilt), 1.0f);
    expectNear(tip.y, 0.8f + std::sin(angle));
}

void checkBonePicking()
{
    glm::mat4 farPose(1.0f);
    farPose[3] = glm::vec4(0.25f, 0.25f, 0.5f, 1.0f);
    glm::mat4 nearPose = farPose;
    nearPose[3].z = -0.5f;
    glm::mat4 clippedPose(nearPose);
    clippedPose[3].z = -2.0f;
    const Skeleton skeleton({{1, "Far", std::nullopt, farPose}, {2, "Near", std::nullopt, nearPose},
        {3, "Clipped", std::nullopt, clippedPose}});
    std::vector<BoneWire> wires;
    buildBoneWires(skeleton, {1, 2, 3}, wires);
    const glm::mat4 projection(1.0f);
    if (pickBone(wires, projection, {500, 225}, {800, 600}, 8) != 2 ||
        pickBone(wires, projection, {250, 112.5f}, {400, 300}, 8) != 2 ||
        pickBone(wires, projection, {-1, 225}, {800, 600}, 8) ||
        pickBone(wires, projection, {500, 375}, {800, 600}, 8))
    {
        throw std::runtime_error("Bone projection, viewport bounds or overlap depth is incorrect");
    }
}
}

int main(int argc, char** argv)
{
    if (argc != 2)
    {
        return 1;
    }
    try
    {
        const auto path = std::filesystem::u8path(argv[1]);
        auto document = importGlb(path);
        const auto& skeleton = document.skeleton;
        if (document.meshes.size() != 1 || document.skins.size() != 1 ||
            skeleton.nodes().size() != 4 || skeleton.nodes().back().parent != SkeletonNodeId{2} ||
            skeleton.nodes()[2].name != "Intermediário")
        {
            throw std::runtime_error("Unexpected default scene structure");
        }
        const auto& mesh = document.meshes[0];
        const auto& joints = document.skins[0];
        if (mesh.skin != 0 || mesh.vertices.size() != 2450 || mesh.indices.size() != 14112 ||
            joints.size() != 2 || joints[0].node != 3 || joints[1].node != 1 ||
            mesh.influences.front().joints[1] != 1 || mesh.influences.front().weights[1] != 1.0f)
        {
            throw std::runtime_error("Incorrect mesh or skin ordering");
        }
        if (std::abs(skeleton.restGlobal(3)[3].x - 1.5f) > 0.0001f ||
            std::abs((skeleton.restGlobal(3) * joints[0].inverseBind)[3].x) > 0.0001f)
        {
            throw std::runtime_error("Incorrect rest pose or inverse bind");
        }
        checkAnimation(document);
        checkSkinning(document);
        checkBonePicking();
        try
        {
            importGlb(path.parent_path() / "missing.glb");
        }
        catch (const std::runtime_error&)
        {
            return 0;
        }
        throw std::runtime_error("Accepted a missing GLB");
    }
    catch (const std::exception& error)
    {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
