#pragma once

#include "two_bone_ik.hpp"

class PoseHistory
{
public:
    explicit PoseHistory(Skeleton& skeleton) : skeleton_(skeleton) {}

    bool begin();
    bool preview(SkeletonNodeId bone, const glm::mat4& local);
    std::optional<glm::vec3> ikPole(const TwoBoneChain& chain) const;
    void previewIkPole(const TwoBoneChain& chain, std::optional<glm::vec3> pole);
    void commit();
    void cancel();
    void clear();
    bool undo();
    bool redo();
    bool active() const { return pending_.has_value(); }
    bool canUndo() const { return !active() && cursor_ > 0; }
    bool canRedo() const { return !active() && cursor_ < actions_.size(); }

private:
    template<typename Value>
    struct Change
    {
        Value before;
        Value after;
    };
    struct Pole
    {
        glm::vec3 position;
        std::array<glm::vec3, 3> joints;
        bool operator==(const Pole& other) const { return position == other.position && joints == other.joints; }
    };
    struct Action
    {
        std::unordered_map<SkeletonNodeId, Change<glm::mat4>> bones;
        std::unordered_map<SkeletonNodeId, Change<std::optional<Pole>>> poles;
    };

    std::array<glm::vec3, 3> jointPositions(const TwoBoneChain& chain) const;
    void apply(const Action& action, bool after);
    void setPole(SkeletonNodeId end, const std::optional<Pole>& pole);

    Skeleton& skeleton_;
    std::unordered_map<SkeletonNodeId, Pole> poles_;
    std::optional<Action> pending_;
    std::vector<Action> actions_;
    std::size_t cursor_ = 0;
};
