#pragma once

#include "skeleton.hpp"

class PoseHistory
{
public:
    explicit PoseHistory(Skeleton& skeleton) : skeleton_(skeleton) {}

    bool begin();
    bool preview(SkeletonNodeId bone, const glm::mat4& local);
    void commit();
    void cancel();
    void clear();
    bool undo();
    bool redo();
    bool active() const { return pending_.has_value(); }
    bool canUndo() const { return !active() && cursor_ > 0; }
    bool canRedo() const { return !active() && cursor_ < actions_.size(); }

private:
    struct Change
    {
        glm::mat4 before;
        glm::mat4 after;
    };
    using Action = std::unordered_map<SkeletonNodeId, Change>;

    Skeleton& skeleton_;
    std::optional<Action> pending_;
    std::vector<Action> actions_;
    std::size_t cursor_ = 0;
};
