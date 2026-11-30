#include "skeleton.hpp"

#include <stdexcept>
#include <utility>

Skeleton::Skeleton(std::vector<SkeletonNode> nodes)
    : nodes_(std::move(nodes)), parentIndices_(nodes_.size()), restGlobals_(nodes_.size())
{
    nodeIndices_.reserve(nodes_.size());
    poseLocals_.reserve(nodes_.size());
    for (std::size_t index = 0; index < nodes_.size(); ++index)
    {
        const SkeletonNode& node = nodes_[index];
        if (!nodeIndices_.emplace(node.id, index).second)
        {
            throw std::invalid_argument("ID de nó duplicado: " + std::to_string(node.id));
        }
        poseLocals_.push_back(node.restLocal);
    }

    std::vector<std::vector<std::size_t>> children(nodes_.size());
    evaluationOrder_.reserve(nodes_.size());
    for (std::size_t index = 0; index < nodes_.size(); ++index)
    {
        const auto parentId = nodes_[index].parent;
        if (!parentId)
        {
            evaluationOrder_.push_back(index);
            continue;
        }

        const auto parent = nodeIndices_.find(*parentId);
        if (parent == nodeIndices_.end())
        {
            throw std::invalid_argument("ID de nó pai inexistente: " + std::to_string(*parentId));
        }
        parentIndices_[index] = parent->second;
        children[parent->second].push_back(index);
    }

    // As raízes iniciam a fila. Cada filho é processado depois do pai.
    for (std::size_t position = 0; position < evaluationOrder_.size(); ++position)
    {
        const std::size_t index = evaluationOrder_[position];
        const auto parent = parentIndices_[index];
        const glm::mat4& local = nodes_[index].restLocal;
        restGlobals_[index] = parent ? restGlobals_[*parent] * local : local;
        for (const std::size_t child : children[index])
        {
            evaluationOrder_.push_back(child);
        }
    }
    if (evaluationOrder_.size() != nodes_.size())
    {
        throw std::invalid_argument("A hierarquia contém um ciclo.");
    }
    poseGlobals_ = restGlobals_;
}

const std::vector<SkeletonNode>& Skeleton::nodes() const
{
    return nodes_;
}

std::optional<SkeletonNodeId> Skeleton::parent(SkeletonNodeId id) const
{
    return nodes_[nodeIndices_.at(id)].parent;
}

const glm::mat4& Skeleton::restGlobal(SkeletonNodeId id) const
{
    return restGlobals_[nodeIndices_.at(id)];
}

const glm::mat4& Skeleton::poseLocal(SkeletonNodeId id) const
{
    return poseLocals_[nodeIndices_.at(id)];
}

const glm::mat4& Skeleton::poseGlobal(SkeletonNodeId id) const
{
    const std::size_t nodeIndex = nodeIndices_.at(id);
    // A primeira leitura da pose acumula de uma vez as mudanças nas matrizes locais.
    if (poseGlobalsDirty_)
    {
        for (const std::size_t index : evaluationOrder_)
        {
            const auto parent = parentIndices_[index];
            const glm::mat4& local = poseLocals_[index];
            poseGlobals_[index] = parent ? poseGlobals_[*parent] * local : local;
        }
        poseGlobalsDirty_ = false;
    }
    return poseGlobals_[nodeIndex];
}

void Skeleton::setPoseLocal(SkeletonNodeId id, const glm::mat4& transform)
{
    auto& local = poseLocals_[nodeIndices_.at(id)];
    if (local == transform)
    {
        return;
    }
    local = transform;
    poseGlobalsDirty_ = true;
    ++poseRevision_;
}

void Skeleton::resetPose()
{
    for (std::size_t index = 0; index < nodes_.size(); ++index)
    {
        poseLocals_[index] = nodes_[index].restLocal;
        poseGlobals_[index] = restGlobals_[index];
    }
    poseGlobalsDirty_ = false;
    ++poseRevision_;
}
