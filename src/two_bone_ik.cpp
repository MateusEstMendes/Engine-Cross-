#include "two_bone_ik.hpp"

#include <glm/ext/matrix_transform.hpp>
#include <glm/geometric.hpp>

#include <algorithm>
#include <cmath>

namespace
{
constexpr double directionTolerance = 1e-6;

template<typename Vector>
bool finite(const Vector& value)
{
    for (glm::length_t index = 0; index < value.length(); ++index)
    {
        if (!std::isfinite(value[index]))
        {
            return false;
        }
    }
    return true;
}

bool invertible(const glm::mat4& matrix)
{
    const float determinant = glm::determinant(glm::mat3(matrix));
    return std::isfinite(determinant) && determinant != 0.0f;
}

glm::dvec3 perpendicular(const glm::dvec3& direction)
{
    const glm::dvec3 axis = std::abs(direction.x) < 0.8 ? glm::dvec3(1, 0, 0) : glm::dvec3(0, 1, 0);
    return glm::normalize(axis - direction * glm::dot(axis, direction));
}

glm::dvec3 directionOr(const glm::dvec3& offset, const glm::dvec3& fallback, double tolerance)
{
    const double length = glm::length(offset);
    return length > tolerance ? offset / length : fallback;
}

glm::dvec3 bendDirection(const glm::dvec3& aim, const glm::dvec3& offset, const glm::dvec3& fallback,
    double tolerance)
{
    return directionOr(offset - aim * glm::dot(aim, offset), fallback, tolerance);
}

glm::mat4 swing(const glm::dvec3& before, const glm::dvec3& after, const glm::dvec3& normal)
{
    const auto from = glm::normalize(before);
    const auto to = glm::normalize(after);
    const auto cross = glm::cross(from, to);
    const double sine = glm::length(cross);
    const double cosine = glm::dot(from, to);
    const auto axis = sine > directionTolerance ? cross / sine :
        bendDirection(from, normal, perpendicular(from), directionTolerance);
    return glm::mat4(glm::rotate(glm::dmat4(1.0), std::atan2(sine, cosine), axis));
}
}

bool validTwoBoneChain(const Skeleton& skeleton, const TwoBoneChain& chain)
{
    const auto& nodes = skeleton.nodes();
    const auto hasParent = [&nodes](SkeletonNodeId child, SkeletonNodeId parent) {
        return std::any_of(nodes.begin(), nodes.end(), [child, parent](const SkeletonNode& node) {
            return node.id == child && node.parent == parent;
        });
    };
    return hasParent(chain.joint, chain.root) && hasParent(chain.end, chain.joint);
}

std::optional<TwoBoneGesture> TwoBoneGesture::fromPose(const Skeleton& skeleton, const TwoBoneChain& chain)
{
    if (!validTwoBoneChain(skeleton, chain))
    {
        return std::nullopt;
    }
    TwoBoneGesture gesture;
    gesture.rootWorld_ = skeleton.poseGlobal(chain.root);
    gesture.jointWorld_ = skeleton.poseGlobal(chain.joint);
    gesture.endWorld_ = skeleton.poseGlobal(chain.end);
    gesture.rootLocalPosition_ = skeleton.poseLocal(chain.root)[3];
    gesture.jointLocalPosition_ = skeleton.poseLocal(chain.joint)[3];
    auto parent = skeleton.parent(chain.root);
    if (parent)
    {
        const auto& world = skeleton.poseGlobal(*parent);
        if (!invertible(world))
        {
            return std::nullopt;
        }
        gesture.inverseParent_ = glm::inverse(world);
    }
    if (!invertible(gesture.rootWorld_) || !invertible(gesture.jointWorld_))
    {
        return std::nullopt;
    }
    const glm::dvec3 root = gesture.root();
    const glm::dvec3 joint = gesture.joint();
    const glm::dvec3 end = gesture.end();
    gesture.firstLength_ = glm::length(joint - root);
    gesture.secondLength_ = glm::length(end - joint);
    if (!std::isfinite(gesture.firstLength_ + gesture.secondLength_) ||
        gesture.firstLength_ <= 0.0 || gesture.secondLength_ <= 0.0)
    {
        return std::nullopt;
    }

    const double tolerance = directionTolerance * (gesture.firstLength_ + gesture.secondLength_);
    const glm::dvec3 fallbackAim = perpendicular(glm::normalize(joint - root));
    const auto aim = directionOr(end - root, fallbackAim, tolerance);
    const auto restRoot = glm::dvec3(skeleton.restGlobal(chain.root)[3]);
    const auto restJoint = glm::dvec3(skeleton.restGlobal(chain.joint)[3]) - restRoot;
    const auto restEnd = glm::dvec3(skeleton.restGlobal(chain.end)[3]) - restRoot;
    const auto restAim = directionOr(restEnd, aim, tolerance);
    const auto restBend = restJoint - restAim * glm::dot(restAim, restJoint);
    const auto fallbackBend = bendDirection(aim, restBend, perpendicular(aim), tolerance);
    // A dobra da pose no início do gesto define o plano de referência.
    gesture.aim_ = glm::vec3(aim);
    gesture.bend_ = glm::vec3(bendDirection(aim, joint - root, fallbackBend, tolerance));
    return gesture;
}

glm::vec3 TwoBoneGesture::pole() const
{
    const auto along = glm::dot(joint() - root(), aim_);
    return root() + aim_ * along + bend_ * static_cast<float>(0.65 * (firstLength_ + secondLength_));
}

std::optional<std::array<glm::mat4, 2>> TwoBoneGesture::solve(const glm::vec3& target,
    const glm::vec3& pole) const
{
    if (!finite(target) || !finite(pole))
    {
        return std::nullopt;
    }
    const glm::dvec3 root = this->root();
    const glm::dvec3 targetOffset = glm::dvec3(target) - root;
    const double maxReach = firstLength_ + secondLength_;
    const double minReach = std::abs(firstLength_ - secondLength_);
    const double tolerance = directionTolerance * maxReach;
    const double distance = glm::clamp(glm::length(targetOffset), minReach, maxReach);
    const auto aim = directionOr(targetOffset, aim_, 0.0);
    const auto fallbackBend = bendDirection(aim, bend_, perpendicular(aim), directionTolerance);
    const auto bend = bendDirection(aim, glm::dvec3(pole) - root, fallbackBend, tolerance);
    // A lei dos cossenos dá o avanço sobre o eixo e a altura do triângulo.
    const double along = distance > 0.0 ?
        (distance + (firstLength_ - secondLength_) * maxReach / distance) * 0.5 : 0.0;
    const double height = distance == maxReach || (distance == minReach && minReach > 0.0) ? 0.0 :
        std::sqrt(std::max(0.0, (firstLength_ - along) * (firstLength_ + along)));
    const auto first = aim * along + bend * height;
    const auto second = aim * distance - first;
    const auto normal = glm::cross(aim, bend);
    auto rotatedRoot = swing(glm::dvec3(joint()) - root, first, normal) * rootWorld_;
    auto rotatedJoint = swing(glm::dvec3(end()) - glm::dvec3(joint()), second, normal) * jointWorld_;
    rotatedRoot[3] = rootWorld_[3];
    rotatedJoint[3] = glm::vec4(root + first, 1.0);
    auto rootLocal = inverseParent_ * rotatedRoot;
    auto jointLocal = glm::inverse(rotatedRoot) * rotatedJoint;
    // As rotações globais preservam a métrica mesmo sob um pai com escala.
    // As translações locais mantêm os pivôs e a extremidade herda a pose.
    rootLocal[3] = rootLocalPosition_;
    jointLocal[3] = jointLocalPosition_;
    for (int column = 0; column < 4; ++column)
    {
        if (!finite(rootLocal[column]) || !finite(jointLocal[column]))
        {
            return std::nullopt;
        }
    }
    return std::array<glm::mat4, 2>{rootLocal, jointLocal};
}
