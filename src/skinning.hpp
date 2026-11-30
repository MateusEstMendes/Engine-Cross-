#pragma once

#include "rig_document.hpp"

#include <glm/mat3x3.hpp>

enum class SkinningPath { Scalar, Sse2 };

struct SkinTransform
{
    glm::mat4 position;
    glm::mat4 normal;
};

using SkinPalette = std::vector<SkinTransform>;

glm::mat3 normalTransform(const glm::mat4& transform);
void buildSkinPalette(const Skeleton& skeleton, const std::vector<RigJoint>& joints, SkinPalette& palette);
void skinVertices(const RigMesh& mesh, const SkinPalette& palette, std::vector<RigVertex>& output, SkinningPath path);
