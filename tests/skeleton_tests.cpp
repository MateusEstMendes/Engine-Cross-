#include "skeleton.hpp"

#include <glm/gtc/matrix_transform.hpp>

#include <cmath>
#include <iostream>
#include <stdexcept>
#include <utility>

namespace
{
constexpr SkeletonNodeId rootId = 0;
constexpr SkeletonNodeId armId = 20;
constexpr SkeletonNodeId spacerId = 81;
constexpr SkeletonNodeId forearmId = 17;
constexpr SkeletonNodeId handId = 42;
constexpr SkeletonNodeId branchId = 91;

glm::mat4 translation(float x, float y, float z)
{
    return glm::translate(glm::mat4{1.0f}, {x, y, z});
}

void expectOrigin(const glm::mat4& transform, const glm::vec3& expected, const char* message)
{
    const glm::vec3 origin{transform * glm::vec4{0.0f, 0.0f, 0.0f, 1.0f}};
    const float error = glm::length(origin - expected);
    if (!std::isfinite(error) || error > 0.0001f)
    {
        throw std::runtime_error(message);
    }
}

void checkPosePropagation()
{
    const auto armLocal = glm::rotate(translation(0.0f, 2.0f, 0.0f), glm::radians(90.0f), {0, 0, 1});
    Skeleton skeleton({
        {handId, "Hand", forearmId, translation(1.0f, 0.0f, 0.0f)},
        {armId, "Arm", rootId, armLocal},
        {branchId, "Branch", armId, translation(0.0f, 1.0f, 0.0f)},
        {forearmId, "Forearm", spacerId, translation(2.0f, 0.0f, 0.0f)},
        {rootId, "Root", std::nullopt, translation(10.0f, 0.0f, 0.0f)},
        {spacerId, "Spacer", armId, translation(1.0f, 0.0f, 0.0f)},
    });

    expectOrigin(skeleton.restGlobal(rootId), {10, 0, 0}, "Unexpected root rest position");
    expectOrigin(skeleton.restGlobal(armId), {10, 2, 0}, "Unexpected arm rest position");
    expectOrigin(skeleton.restGlobal(spacerId), {10, 3, 0}, "Unexpected spacer rest position");
    expectOrigin(skeleton.restGlobal(forearmId), {10, 5, 0}, "Unexpected forearm rest position");
    expectOrigin(skeleton.poseGlobal(handId), {10, 6, 0}, "Initial pose must match the rest pose");
    expectOrigin(skeleton.poseLocal(handId), {1, 0, 0}, "Hand local transform changed");

    skeleton.setPoseLocal(spacerId, glm::scale(translation(1.0f, 0.0f, 0.0f), {2, 1, 1}));
    expectOrigin(skeleton.poseGlobal(handId), {10, 9, 0}, "Spacer scale did not reach the hand");
    expectOrigin(skeleton.poseGlobal(forearmId), {10, 7, 0}, "Spacer scale did not reach the forearm");
    expectOrigin(skeleton.poseGlobal(branchId), {9, 2, 0}, "Spacer edit affected a sibling branch");
    expectOrigin(skeleton.restGlobal(handId), {10, 6, 0}, "Editing the pose changed the rest transform");

    skeleton.setPoseLocal(rootId, translation(20.0f, 0.0f, 0.0f));
    expectOrigin(skeleton.poseGlobal(handId), {20, 9, 0}, "Root change did not invalidate the global pose");
    skeleton.resetPose();
    expectOrigin(skeleton.poseLocal(rootId), {10, 0, 0}, "Reset did not restore the local pose");
    expectOrigin(skeleton.poseGlobal(handId), {10, 6, 0}, "Reset did not restore the global pose");
}

void expectInvalidHierarchy(std::vector<SkeletonNode> nodes, const char* message)
{
    try
    {
        Skeleton skeleton(std::move(nodes));
    }
    catch (const std::invalid_argument&)
    {
        return;
    }
    throw std::runtime_error(message);
}

void checkInvalidHierarchies()
{
    expectInvalidHierarchy({{rootId, "Root", rootId}}, "Accepted a node as its own parent");
    expectInvalidHierarchy({{rootId, "Root", std::nullopt}, {armId, "Arm", handId}, {handId, "Hand", armId}},
                           "Accepted a cycle disconnected from the root");
    expectInvalidHierarchy({{armId, "Arm", rootId}}, "Accepted a missing parent");
    expectInvalidHierarchy({{rootId, "Root", std::nullopt}, {rootId, "Duplicate", std::nullopt}},
                           "Accepted a duplicate node ID");
}
}

int main()
{
    try
    {
        checkPosePropagation();
        checkInvalidHierarchies();
    }
    catch (const std::exception& error)
    {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
