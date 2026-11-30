#include "pose_history.hpp"

#include <cmath>
#include <utility>

bool PoseHistory::begin()
{
    if (active())
    {
        return false;
    }
    pending_.emplace();
    return true;
}

bool PoseHistory::preview(SkeletonNodeId bone, const glm::mat4& local)
{
    if (!active())
    {
        return false;
    }
    for (int column = 0; column < 4; ++column)
    {
        for (int row = 0; row < 4; ++row)
        {
            if (!std::isfinite(local[column][row]))
            {
                return false;
            }
        }
    }
    auto& change = pending_->try_emplace(bone, Change{skeleton_.poseLocal(bone), local}).first->second;
    change.after = local;
    skeleton_.setPoseLocal(bone, local);
    return true;
}

void PoseHistory::commit()
{
    if (!active())
    {
        return;
    }
    for (auto change = pending_->begin(); change != pending_->end();)
    {
        if (change->second.before == change->second.after)
        {
            change = pending_->erase(change);
        }
        else
        {
            ++change;
        }
    }
    if (!pending_->empty())
    {
        actions_.erase(actions_.begin() + cursor_, actions_.end());
        actions_.push_back(std::move(*pending_));
        ++cursor_;
    }
    pending_.reset();
}

void PoseHistory::cancel()
{
    if (active())
    {
        for (const auto& [bone, change] : *pending_)
        {
            skeleton_.setPoseLocal(bone, change.before);
        }
        pending_.reset();
    }
}

void PoseHistory::clear()
{
    cancel();
    actions_.clear();
    cursor_ = 0;
}

bool PoseHistory::undo()
{
    if (!canUndo())
    {
        return false;
    }
    for (const auto& [bone, change] : actions_[--cursor_])
    {
        skeleton_.setPoseLocal(bone, change.before);
    }
    return true;
}

bool PoseHistory::redo()
{
    if (!canRedo())
    {
        return false;
    }
    for (const auto& [bone, change] : actions_[cursor_++])
    {
        skeleton_.setPoseLocal(bone, change.after);
    }
    return true;
}
