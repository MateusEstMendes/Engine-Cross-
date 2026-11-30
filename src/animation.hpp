#pragma once

#include "skeleton.hpp"

#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

#include <array>

enum class AnimationProperty : std::size_t { Translation, Rotation, Scale };
enum class AnimationInterpolation { Step, Linear, CubicSpline };

struct AnimationKey
{
    float time;
    glm::vec4 value{};
    glm::vec4 inTangent{};
    glm::vec4 outTangent{};
};

struct AnimationCurve
{
    AnimationInterpolation interpolation;
    std::vector<AnimationKey> keys;
};

struct AnimationTrack
{
    SkeletonNodeId node;
    glm::vec3 restTranslation{0.0f};
    glm::vec4 restRotation{0.0f, 0.0f, 0.0f, 1.0f};
    glm::vec3 restScale{1.0f};
    std::array<std::optional<AnimationCurve>, 3> curves{};
};

struct AnimationClip
{
    std::string name;
    float duration = 0.0f;
    std::vector<AnimationTrack> tracks;
};

class AnimationPlayer
{
public:
    AnimationPlayer(Skeleton& skeleton, const std::vector<AnimationClip>& clips);
    void select(std::size_t clip);
    void seek(float seconds);
    void update(float deltaSeconds);
    void play();
    void pause();
    void resetOnNextSample() { resetOnNextSample_ = true; }

    std::size_t selected() const { return selected_; }
    float time() const { return time_; }
    bool playing() const { return playing_; }
    bool looping = true;
    std::uint64_t revision() const { return revision_; }

private:
    Skeleton& skeleton_;
    const std::vector<AnimationClip>& clips_;
    std::size_t selected_ = 0;
    float time_ = 0.0f;
    bool playing_ = false;
    bool resetOnNextSample_ = false;
    std::uint64_t revision_ = 0;
};
