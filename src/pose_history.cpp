#include "pose_history.hpp"

#include <cmath>
#include <utility>

namespace
{
template<typename Changes>
void removeUnchanged(Changes& changes)
{
    for (auto entry = changes.begin(); entry != changes.end();)
    {
        if (entry->second.before == entry->second.after)
        {
            entry = changes.erase(entry);
        }
        else
        {
            ++entry;
        }
    }
}
}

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
    auto& change = pending_->bones.try_emplace(bone, Change<glm::mat4>{skeleton_.poseLocal(bone), local}).first->second;
    change.after = local;
    skeleton_.setPoseLocal(bone, local);
    return true;
}

std::array<glm::vec3, 3> PoseHistory::jointPositions(const TwoBoneChain& chain) const
{
    return {glm::vec3(skeleton_.poseGlobal(chain.root)[3]), glm::vec3(skeleton_.poseGlobal(chain.joint)[3]),
        glm::vec3(skeleton_.poseGlobal(chain.end)[3])};
}

std::optional<glm::vec3> PoseHistory::ikPole(const TwoBoneChain& chain) const
{
    const auto entry = poles_.find(chain.end);
    // Uma edição em FK pode mudar os pivôs e invalidar a referência do pole.
    if (entry != poles_.end() && entry->second.joints == jointPositions(chain))
    {
        return entry->second.position;
    }
    return std::nullopt;
}

void PoseHistory::previewIkPole(const TwoBoneChain& chain, std::optional<glm::vec3> pole)
{
    if (!active())
    {
        return;
    }
    const auto entry = poles_.find(chain.end);
    const std::optional<Pole> previous = entry == poles_.end() ? std::nullopt : std::optional<Pole>(entry->second);
    auto& change = pending_->poles.try_emplace(chain.end, Change<std::optional<Pole>>{previous, previous}).first->second;
    change.after = pole ? std::optional<Pole>(Pole{*pole, jointPositions(chain)}) : std::nullopt;
    setPole(chain.end, change.after);
}

void PoseHistory::setPole(SkeletonNodeId end, const std::optional<Pole>& pole)
{
    if (pole)
    {
        poles_.insert_or_assign(end, *pole);
    }
    else
    {
        poles_.erase(end);
    }
}

void PoseHistory::apply(const Action& action, bool after)
{
    for (const auto& [bone, change] : action.bones)
    {
        skeleton_.setPoseLocal(bone, after ? change.after : change.before);
    }
    for (const auto& [end, change] : action.poles)
    {
        setPole(end, after ? change.after : change.before);
    }
}

void PoseHistory::commit()
{
    if (!active())
    {
        return;
    }
    removeUnchanged(pending_->bones);
    removeUnchanged(pending_->poles);
    if (!pending_->bones.empty() || !pending_->poles.empty())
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
        apply(*pending_, false);
        pending_.reset();
    }
}

void PoseHistory::clear()
{
    cancel();
    actions_.clear();
    poles_.clear();
    cursor_ = 0;
}

bool PoseHistory::undo()
{
    if (!canUndo())
    {
        return false;
    }
    apply(actions_[--cursor_], false);
    return true;
}

bool PoseHistory::redo()
{
    if (!canRedo())
    {
        return false;
    }
    apply(actions_[cursor_++], true);
    return true;
}
