#include "pose_tools.hpp"

#include <glm/ext/matrix_transform.hpp>

#include <cmath>
#include <iostream>
#include <stdexcept>

namespace
{
void require(bool condition, const char* message)
{
    if (!condition)
    {
        throw std::runtime_error(message);
    }
}

glm::mat4 transform(glm::vec3 translation, float angle, glm::vec3 axis)
{
    return glm::rotate(glm::translate(glm::mat4(1), translation), angle, axis);
}

bool near(const glm::mat4& a, const glm::mat4& b)
{
    for (int column = 0; column < 4; ++column)
    {
        if (glm::length(a[column] - b[column]) > 0.0001f)
        {
            return false;
        }
    }
    return true;
}
}

int main()
{
    try
    {
        const auto rootRest = transform({0, 1, 0}, 0.5f, {0, 1, 0});
        const auto leftRest = transform({-1, 0, 0}, 0.7f, {0, 0, 1});
        const auto rightRest = transform({1, 0, 0}, -0.9f, {1, 0, 0});
        const auto leftChild = transform({0, 1, 0}, 0.3f, {0, 1, 0});
        const auto rightChild = transform({0, 1, 0}, -0.4f, {0, 0, 1});
        Skeleton skeleton({
            {20, "Braço.L", 9, leftRest}, {90, "R_Braço", 9, rightRest},
            {65, "Left-Hand", 20, leftChild}, {72, "Right-Hand", 90, rightChild},
            {9, "Tronco", std::nullopt, rootRest},
            {17, "Foot.L", 9}, {19, "foot_l", 9}, {22, "Foot.R", 9},
            {111, "Cabeça", 9}, {112, "Singular", 9, glm::mat4(0)},
        });
        PoseHistory history(skeleton);
        PoseTools tools(skeleton, history);
        require(!tools.canPaste() && !tools.paste(), "An empty clipboard accepted paste");
        const auto proposed = tools.suggestPairs({20, 90, 65, 72, 9, 17, 19, 22, 111});
        require(proposed.size() == 2 && proposed[0].left == 20 && proposed[0].right == 90 &&
            proposed[1].left == 65 && proposed[1].right == 72 && tools.pairs().empty(),
            "Suggestions missed a pair, accepted ambiguity or registered without confirmation");
        require(tools.addPair(proposed[0]) && tools.addPair(proposed[1]) &&
            !tools.addPair({20, 22}) && !tools.addPair({111, 111}) &&
            !tools.addPair({111, 999}) && !tools.addPair({111, 112}), "Invalid mirror pair was accepted");
        require(tools.mirror(MirrorDirection::Swap) && !history.canUndo(), "Mirroring rest added a history action");

        const auto leftDelta = transform({0.1f, 0.4f, -0.2f}, 0.4f, {0, 0, 1});
        const auto rightDelta = transform({-0.2f, 0, 0.2f}, 0.5f, {0, 1, 0});
        const auto leftPose = leftRest * leftDelta;
        const auto rightPose = rightRest * rightDelta;
        const auto handPose = leftChild * leftDelta;
        const auto headPose = transform({0, 1, 0}, 0.2f, {0, 0, 1});
        skeleton.setPoseLocal(20, leftPose);
        skeleton.setPoseLocal(90, rightPose);
        skeleton.setPoseLocal(65, handPose);
        skeleton.setPoseLocal(111, headPose);
        require(tools.copy() && !history.canUndo() && tools.reset(), "Copy or Reset Pose failed");
        require(skeleton.poseLocal(20) == leftRest && skeleton.poseLocal(65) == leftChild &&
            skeleton.poseLocal(111) == glm::mat4(1), "Reset did not cover every node");
        require(history.undo() && !history.canUndo() && skeleton.poseLocal(20) == leftPose &&
            skeleton.poseLocal(65) == handPose && skeleton.poseLocal(111) == headPose,
            "Reset was not one action");
        require(history.redo() && tools.paste() && skeleton.poseLocal(90) == rightPose &&
            skeleton.poseLocal(65) == handPose && skeleton.poseLocal(111) == headPose, "Paste lost the snapshot");
        require(history.undo() && skeleton.poseLocal(90) == rightRest && skeleton.poseLocal(65) == leftChild &&
            history.redo() && skeleton.poseLocal(65) == handPose, "Paste was not one undo/redo action");
        require(history.begin() && !tools.copy() && !tools.reset() && !tools.paste() &&
            !tools.mirror(MirrorDirection::Swap) && history.active(), "Command interrupted an active gesture");
        history.cancel();
        history.clear();

        require(tools.mirror(MirrorDirection::LeftToRight) && skeleton.poseLocal(20) == leftPose &&
            skeleton.poseLocal(65) == handPose && skeleton.poseLocal(111) == headPose, "L to R edited the wrong nodes");
        // Compara o movimento no referencial do rig depois de levar cada pivô à origem.
        glm::mat4 reflection(1.0f);
        reflection[0][0] = -1.0f;
        for (const auto pair : proposed)
        {
            auto restFrom = skeleton.restGlobal(pair.left);
            auto restTo = skeleton.restGlobal(pair.right);
            restFrom[3] = restTo[3] = glm::vec4(0, 0, 0, 1);
            const auto& restLocalFrom = pair.left == 20 ? leftRest : leftChild;
            const auto& restLocalTo = pair.right == 90 ? rightRest : rightChild;
            const auto motionFrom = restFrom * glm::inverse(restLocalFrom) * skeleton.poseLocal(pair.left) *
                glm::inverse(restFrom);
            const auto motionTo = restTo * glm::inverse(restLocalTo) * skeleton.poseLocal(pair.right) *
                glm::inverse(restTo);
            require(near(motionTo, reflection * motionFrom * reflection), "Motion was not reflected in the rig YZ plane");
        }
        const auto mirroredRight = skeleton.poseLocal(90);
        const auto mirroredHand = skeleton.poseLocal(72);
        require(history.undo() && !history.canUndo() && skeleton.poseLocal(90) == rightPose &&
            skeleton.poseLocal(72) == rightChild && history.redo() && skeleton.poseLocal(90) == mirroredRight &&
            skeleton.poseLocal(72) == mirroredHand, "Mirroring multiple pairs was not a single action");
        require(history.undo() && tools.mirror(MirrorDirection::RightToLeft) &&
            skeleton.poseLocal(90) == rightPose && skeleton.poseLocal(65) == leftChild &&
            skeleton.poseLocal(20) != leftPose, "R to L did not use the right side");
        require(history.undo() && tools.mirror(MirrorDirection::Swap) &&
            skeleton.poseLocal(20) != leftPose && near(skeleton.poseLocal(90), mirroredRight) &&
            tools.mirror(MirrorDirection::Swap) && near(skeleton.poseLocal(20), leftPose) &&
            near(skeleton.poseLocal(90), rightPose) && near(skeleton.poseLocal(65), handPose) &&
            near(skeleton.poseLocal(72), rightChild) && skeleton.poseLocal(111) == headPose,
            "Two swaps did not restore the pose");
        require(skeleton.restGlobal(20) == rootRest * leftRest, "Pose commands changed the rest pose");
        tools.removePair(proposed[0]);
        require(tools.pairs().size() == 1, "Pair removal failed");
    }
    catch (const std::exception& error)
    {
        std::cerr << error.what() << '\n';
        return 1;
    }
    return 0;
}
