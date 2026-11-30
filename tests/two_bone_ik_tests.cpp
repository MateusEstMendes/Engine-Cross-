#include "two_bone_ik.hpp"

#include <glm/ext/matrix_transform.hpp>

#include <cmath>
#include <iostream>
#include <stdexcept>

namespace
{
const TwoBoneChain chain{14, 20, 42};

void require(bool condition, const char* message)
{
    if (!condition)
    {
        throw std::runtime_error(message);
    }
}

bool near(const glm::vec3& a, const glm::vec3& b)
{
    return glm::length(a - b) < 0.0001f;
}

glm::mat4 offset(float x, float y = 0.0f)
{
    return glm::translate(glm::mat4(1.0f), glm::vec3(x, y, 0.0f));
}

Skeleton makeSkeleton(float secondLength, const glm::mat4& parent = glm::mat4(1.0f))
{
    return Skeleton({
        {42, "Ponta", 20, offset(secondLength)},
        {10, "Pai", std::nullopt, parent},
        {20, "Articulação", 14, offset(1.0f)},
        {14, "Raiz", 10, offset(0.0f, 0.5f)},
    });
}

TwoBoneGesture verifySolution(Skeleton skeleton, const glm::vec3& goal, const glm::vec3& pole,
    const glm::vec3& expected)
{
    const auto reference = TwoBoneGesture::fromPose(skeleton, chain);
    require(reference.has_value(), "Could not start an IK gesture");
    const auto solution = reference->solve(goal, pole);
    require(solution.has_value(), "IK returned no solution");
    require((*solution)[0][3] == skeleton.poseLocal(chain.root)[3] &&
        (*solution)[1][3] == skeleton.poseLocal(chain.joint)[3], "IK moved a local pivot");
    skeleton.setPoseLocal(chain.root, (*solution)[0]);
    skeleton.setPoseLocal(chain.joint, (*solution)[1]);
    const auto solved = TwoBoneGesture::fromPose(skeleton, chain);
    require(solved && near(solved->root(), reference->root()) && near(solved->end(), expected),
        "IK did not hold the root and solve the expected end position");
    require(std::abs(glm::length(solved->joint() - solved->root()) -
        glm::length(reference->joint() - reference->root())) < 0.0001f &&
        std::abs(glm::length(solved->end() - solved->joint()) -
        glm::length(reference->end() - reference->joint())) < 0.0001f, "IK changed segment lengths");
    return *solved;
}
}

int main()
{
    try
    {
        const auto equal = makeSkeleton(1.0f);
        const glm::vec3 root(0, 0.5f, 0);
        const auto extend = root + glm::vec3(2, 0, 0);
        const auto inReach = root + glm::vec3(1, 0, 0);
        const auto pole = root + glm::vec3(0, 2, 0);
        const auto bent = verifySolution(equal, inReach, pole, inReach);
        require(bent.joint().y > root.y && verifySolution(equal, inReach, 2.0f * root - pole, inReach).joint().y < root.y,
            "Pole direction did not control the bend");
        verifySolution(equal, extend, pole, extend);
        verifySolution(equal, root + glm::vec3(4, 0, 0), pole, extend);
        verifySolution(equal, root - glm::vec3(4, 0, 0), pole, root - glm::vec3(2, 0, 0));
        verifySolution(equal, root, pole, root);
        verifySolution(makeSkeleton(0.5f), root, pole, root + glm::vec3(0.5f, 0, 0));
        verifySolution(makeSkeleton(1.5f), root, pole, root + glm::vec3(0.5f, 0, 0));
        verifySolution(equal, inReach, extend, inReach);

        auto bentSkeleton = equal;
        bentSkeleton.setPoseLocal(chain.joint, glm::rotate(offset(1.0f), 0.5f, glm::vec3(0, 0, 1)));
        const auto reference = *TwoBoneGesture::fromPose(bentSkeleton, chain);
        const auto aim = glm::normalize(reference.end() - root);
        const auto target = root + aim;
        const auto aligned = verifySolution(bentSkeleton, target, root + 2.0f * aim, target);
        const auto side = glm::cross(aim, reference.joint() - root);
        require(glm::dot(side, glm::cross(aim, aligned.joint() - root)) > 0.0f,
            "An aligned pole lost the starting bend");

        const auto parent = glm::scale(glm::rotate(offset(2.0f), 0.3f, glm::vec3(0, 0, 1)),
            glm::vec3(2.0f, 0.7f, 1.4f));
        const auto scaled = makeSkeleton(1.0f, parent);
        const auto scaledRoot = glm::vec3(scaled.poseGlobal(chain.root)[3]);
        const auto scaledTarget = scaledRoot + glm::vec3(1.4f, -0.6f, 0.7f);
        verifySolution(scaled, scaledTarget, scaledRoot + glm::vec3(0, 0, 2), scaledTarget);

        require(!validTwoBoneChain(equal, {10, 20, 42}) && !validTwoBoneChain(equal, {14, 20, 999}) &&
            !validTwoBoneChain(equal, {14, 14, 20}), "Invalid hierarchy was accepted");
        require(!TwoBoneGesture::fromPose(makeSkeleton(0.0f), chain) &&
            !TwoBoneGesture::fromPose(makeSkeleton(1.0f, glm::mat4(0.0f)), chain), "Degenerate pose was accepted");
    }
    catch (const std::exception& error)
    {
        std::cerr << error.what() << '\n';
        return 1;
    }
    return 0;
}
