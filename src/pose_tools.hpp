#pragma once

#include "pose_history.hpp"

struct MirrorPair
{
    SkeletonNodeId left;
    SkeletonNodeId right;
};

enum class MirrorDirection { LeftToRight, RightToLeft, Swap };

class PoseTools
{
public:
    PoseTools(const Skeleton& skeleton, PoseHistory& history) : skeleton_(skeleton), history_(history) {}

    bool reset();
    bool copy();
    bool paste();
    bool canPaste() const { return !clipboard_.empty(); }
    bool mirror(MirrorDirection direction);
    const std::vector<MirrorPair>& pairs() const { return pairs_; }
    bool addPair(MirrorPair pair);
    void removePair(MirrorPair pair);
    std::vector<MirrorPair> suggestPairs(const std::vector<SkeletonNodeId>& bones) const;

private:
    using Pose = std::vector<std::pair<SkeletonNodeId, glm::mat4>>;
    bool apply(const Pose& pose);
    bool isPaired(SkeletonNodeId id) const;

    const Skeleton& skeleton_;
    PoseHistory& history_;
    Pose clipboard_;
    std::vector<MirrorPair> pairs_;
};
