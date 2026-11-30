#pragma once

#include "skeleton.hpp"

#include <array>

struct TwoBoneChain
{
    SkeletonNodeId root;
    SkeletonNodeId joint;
    SkeletonNodeId end;
};

bool validTwoBoneChain(const Skeleton& skeleton, const TwoBoneChain& chain);

class TwoBoneGesture
{
public:
    static std::optional<TwoBoneGesture> fromPose(const Skeleton& skeleton, const TwoBoneChain& chain);

    glm::vec3 root() const { return glm::vec3(rootWorld_[3]); }
    glm::vec3 joint() const { return glm::vec3(jointWorld_[3]); }
    glm::vec3 end() const { return glm::vec3(endWorld_[3]); }
    glm::vec3 pole() const;
    std::optional<std::array<glm::mat4, 3>> solve(const glm::vec3& target, const glm::vec3& pole) const;

private:
    glm::mat4 parentWorld_{1.0f};
    glm::mat4 inverseParent_{1.0f};
    glm::mat4 rootWorld_;
    glm::mat4 jointWorld_;
    glm::mat4 endWorld_;
    glm::mat4 rootLocal_;
    glm::mat4 jointLocal_;
    glm::mat4 endLocal_;
    glm::vec3 aim_;
    glm::vec3 bend_;
    double firstLength_;
    double secondLength_;
};
