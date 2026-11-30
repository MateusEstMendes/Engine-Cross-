#include "animation.hpp"

#include <glm/ext/matrix_transform.hpp>
#include <glm/gtc/quaternion.hpp>

#include <algorithm>
#include <cmath>

namespace
{
glm::quat quaternion(const glm::vec4& value)
{
    return glm::quat(value.w, value.x, value.y, value.z);
}

glm::vec4 sample(const AnimationCurve& curve, float time, bool rotation)
{
    const auto& keys = curve.keys;
    if (time <= keys.front().time)
    {
        return keys.front().value;
    }
    if (time >= keys.back().time)
    {
        return keys.back().value;
    }
    const auto right = std::upper_bound(keys.begin(), keys.end(), time,
        [](float seconds, const AnimationKey& key) { return seconds < key.time; });
    const auto& left = *(right - 1);
    if (curve.interpolation == AnimationInterpolation::Step)
    {
        return left.value;
    }
    const float interval = right->time - left.time;
    const float t = (time - left.time) / interval;
    if (curve.interpolation == AnimationInterpolation::Linear)
    {
        if (rotation)
        {
            const auto value = glm::slerp(glm::normalize(quaternion(left.value)),
                glm::normalize(quaternion(right->value)), t);
            return {value.x, value.y, value.z, value.w};
        }
        return glm::mix(left.value, right->value, t);
    }

    // As tangentes do glTF são derivadas por segundo.
    const float t2 = t * t;
    const float t3 = t2 * t;
    return (2 * t3 - 3 * t2 + 1) * left.value + (t3 - 2 * t2 + t) * interval * left.outTangent
        + (-2 * t3 + 3 * t2) * right->value + (t3 - t2) * interval * right->inTangent;
}

void applyPose(Skeleton& skeleton, const AnimationClip& clip, float time)
{
    for (const auto& track : clip.tracks)
    {
        const auto& translation = track.curves[static_cast<std::size_t>(AnimationProperty::Translation)];
        const auto& rotation = track.curves[static_cast<std::size_t>(AnimationProperty::Rotation)];
        const auto& scale = track.curves[static_cast<std::size_t>(AnimationProperty::Scale)];
        const glm::vec3 position = translation ? glm::vec3(sample(*translation, time, false)) : track.restTranslation;
        auto orientation = quaternion(rotation ? sample(*rotation, time, true) : track.restRotation);
        orientation = glm::dot(orientation, orientation) > 0.0f
            ? glm::normalize(orientation) : quaternion(track.restRotation);
        const glm::vec3 size = scale ? glm::vec3(sample(*scale, time, false)) : track.restScale;
        skeleton.setPoseLocal(track.node, glm::scale(
            glm::translate(glm::mat4(1.0f), position) * glm::mat4_cast(orientation), size));
    }
}
}

AnimationPlayer::AnimationPlayer(Skeleton& skeleton, const std::vector<AnimationClip>& clips)
    : skeleton_(skeleton), clips_(clips)
{
    if (!clips_.empty())
    {
        select(0);
    }
}

void AnimationPlayer::select(std::size_t clip)
{
    clips_.at(clip);
    selected_ = clip;
    playing_ = false;
    skeleton_.resetPose();
    resetOnNextSample_ = false;
    seek(0.0f);
}

void AnimationPlayer::seek(float seconds)
{
    const auto& clip = clips_.at(selected_);
    if (resetOnNextSample_)
    {
        skeleton_.resetPose();
        resetOnNextSample_ = false;
    }
    time_ = std::clamp(seconds, 0.0f, clip.duration);
    applyPose(skeleton_, clip, time_);
    ++revision_;
}

void AnimationPlayer::update(float deltaSeconds)
{
    if (!playing_ || deltaSeconds <= 0.0f)
    {
        return;
    }
    const float duration = clips_[selected_].duration;
    const float next = time_ + deltaSeconds;
    if (next < duration)
    {
        seek(next);
    }
    else if (looping)
    {
        seek(std::fmod(next, duration));
    }
    else
    {
        seek(duration);
        pause();
    }
}

void AnimationPlayer::play()
{
    const auto& clip = clips_.at(selected_);
    if (clip.duration > 0.0f)
    {
        if (time_ >= clip.duration)
        {
            seek(0.0f);
        }
        playing_ = true;
    }
}

void AnimationPlayer::pause()
{
    playing_ = false;
}
