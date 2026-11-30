#include "pose_tools.hpp"

#include <algorithm>
#include <cmath>
#include <map>
#include <string_view>

namespace
{
const SkeletonNode* findNode(const Skeleton& skeleton, SkeletonNodeId id)
{
    const auto& nodes = skeleton.nodes();
    const auto entry = std::find_if(nodes.begin(), nodes.end(), [id](const SkeletonNode& node) {
        return node.id == id;
    });
    return entry == nodes.end() ? nullptr : &*entry;
}

bool invertible(const glm::mat4& transform)
{
    const float determinant = glm::determinant(glm::mat3(transform));
    return std::isfinite(determinant) && determinant != 0.0f;
}

std::optional<std::pair<std::string, bool>> sideName(std::string name)
{
    for (char& letter : name)
    {
        if (letter >= 'A' && letter <= 'Z')
        {
            letter += 'a' - 'A';
        }
    }
    const auto first = name.find_first_of("._- ");
    const auto last = name.find_last_of("._- ");
    if (first == std::string::npos)
    {
        return std::nullopt;
    }
    const auto side = [](std::string_view token) -> std::optional<bool> {
        if (token == "l" || token == "left") return true;
        if (token == "r" || token == "right") return false;
        return std::nullopt;
    };
    const auto prefix = side(std::string_view(name).substr(0, first));
    const auto suffix = side(std::string_view(name).substr(last + 1));
    if (prefix && !suffix && first + 1 < name.size())
    {
        return std::make_pair(name.substr(first + 1), *prefix);
    }
    if (suffix && !prefix && last > 0)
    {
        return std::make_pair(name.substr(0, last), *suffix);
    }
    return std::nullopt;
}
}

bool PoseTools::apply(const Pose& pose)
{
    if (pose.empty() || !history_.begin())
    {
        return false;
    }
    for (const auto& [bone, local] : pose)
    {
        if (!history_.preview(bone, local))
        {
            history_.cancel();
            return false;
        }
    }
    history_.commit();
    return true;
}

bool PoseTools::reset()
{
    Pose rest;
    for (const auto& node : skeleton_.nodes())
    {
        rest.emplace_back(node.id, node.restLocal);
    }
    return apply(rest);
}

bool PoseTools::copy()
{
    if (history_.active())
    {
        return false;
    }
    clipboard_.clear();
    for (const auto& node : skeleton_.nodes())
    {
        clipboard_.emplace_back(node.id, skeleton_.poseLocal(node.id));
    }
    return canPaste();
}

bool PoseTools::paste()
{
    return apply(clipboard_);
}

bool PoseTools::mirror(MirrorDirection direction)
{
    glm::mat4 reflection(1.0f);
    reflection[0][0] = -1.0f;
    Pose mirrored;
    const auto append = [&](SkeletonNodeId from, SkeletonNodeId to) {
        auto fromBasis = skeleton_.restGlobal(from);
        auto toBasis = skeleton_.restGlobal(to);
        // Reflete o delta sobre o repouso. Cada lado conserva seu pivô de repouso.
        fromBasis[3] = toBasis[3] = glm::vec4(0, 0, 0, 1);
        const auto basis = glm::inverse(toBasis) * reflection * fromBasis;
        const auto& fromRest = findNode(skeleton_, from)->restLocal;
        const auto& toRest = findNode(skeleton_, to)->restLocal;
        const auto& local = skeleton_.poseLocal(from);
        const auto delta = glm::inverse(fromRest) * local;
        mirrored.emplace_back(to, local == fromRest ? toRest : toRest * basis * delta * glm::inverse(basis));
    };
    // Calcula os dois lados antes de editar para que a troca use a mesma pose de origem.
    for (const auto& pair : pairs_)
    {
        if (direction != MirrorDirection::RightToLeft)
        {
            append(pair.left, pair.right);
        }
        if (direction != MirrorDirection::LeftToRight)
        {
            append(pair.right, pair.left);
        }
    }
    return apply(mirrored);
}

bool PoseTools::isPaired(SkeletonNodeId id) const
{
    return std::any_of(pairs_.begin(), pairs_.end(), [id](const MirrorPair& pair) {
        return id == pair.left || id == pair.right;
    });
}

bool PoseTools::addPair(MirrorPair pair)
{
    const auto* left = findNode(skeleton_, pair.left);
    const auto* right = findNode(skeleton_, pair.right);
    if (history_.active() || !left || !right || pair.left == pair.right || isPaired(pair.left) ||
        isPaired(pair.right) || !invertible(left->restLocal) || !invertible(right->restLocal) ||
        !invertible(skeleton_.restGlobal(pair.left)) || !invertible(skeleton_.restGlobal(pair.right)))
    {
        return false;
    }
    pairs_.push_back(pair);
    return true;
}

void PoseTools::removePair(MirrorPair pair)
{
    if (!history_.active())
    {
        pairs_.erase(std::remove_if(pairs_.begin(), pairs_.end(), [pair](const MirrorPair& entry) {
            return entry.left == pair.left && entry.right == pair.right;
        }), pairs_.end());
    }
}

std::vector<MirrorPair> PoseTools::suggestPairs(const std::vector<SkeletonNodeId>& bones) const
{
    struct Candidates
    {
        std::vector<SkeletonNodeId> left;
        std::vector<SkeletonNodeId> right;
    };
    std::map<std::string, Candidates> groups;
    for (const auto bone : bones)
    {
        const auto* node = findNode(skeleton_, bone);
        if (node && invertible(node->restLocal) && invertible(skeleton_.restGlobal(bone)))
        {
            if (const auto tagged = sideName(node->name))
            {
                auto& candidates = groups[tagged->first];
                (tagged->second ? candidates.left : candidates.right).push_back(bone);
            }
        }
    }
    std::vector<MirrorPair> suggestions;
    for (const auto& entry : groups)
    {
        const auto& [left, right] = entry.second;
        if (left.size() == 1 && right.size() == 1 && !isPaired(left.front()) && !isPaired(right.front()))
        {
            suggestions.push_back({left.front(), right.front()});
        }
    }
    return suggestions;
}
