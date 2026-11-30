#include "skinning.hpp"

#include <glm/gtc/matrix_inverse.hpp>
#include <glm/gtc/type_ptr.hpp>

#include <cmath>

#if defined(__SSE2__) || defined(_M_X64)
#include <emmintrin.h>
#endif

namespace
{
glm::vec3 unitNormal(const glm::vec3& vector, const glm::vec3& fallback)
{
    const float squared = glm::dot(vector, vector);
    return squared > 0.0f && std::isfinite(squared) ? vector / std::sqrt(squared) : fallback;
}

RigVertex skinScalar(const RigVertex& vertex, const VertexInfluences& influences, const SkinPalette& palette)
{
    glm::vec4 position(0.0f);
    glm::vec4 normal(0.0f);
    for (std::size_t slot = 0; slot < influences.weights.size(); ++slot)
    {
        const float weight = influences.weights[slot];
        if (weight != 0.0f)
        {
            const auto& transform = palette[influences.joints[slot]];
            position += (transform.position * glm::vec4(vertex.position, 1.0f)) * weight;
            normal += (transform.normal * glm::vec4(vertex.normal, 0.0f)) * weight;
        }
    }
    return {glm::vec3(position), unitNormal(glm::vec3(normal), vertex.normal)};
}

#if defined(__SSE2__) || defined(_M_X64)
__m128 multiplyDirection(const glm::mat4& matrix, const glm::vec3& direction)
{
    const float* columns = glm::value_ptr(matrix);
    return _mm_add_ps(_mm_add_ps(_mm_mul_ps(_mm_loadu_ps(columns), _mm_set1_ps(direction.x)),
        _mm_mul_ps(_mm_loadu_ps(columns + 4), _mm_set1_ps(direction.y))),
        _mm_mul_ps(_mm_loadu_ps(columns + 8), _mm_set1_ps(direction.z)));
}

RigVertex skinSse2(const RigVertex& vertex, const VertexInfluences& influences, const SkinPalette& palette)
{
    __m128 position = _mm_setzero_ps();
    __m128 normal = _mm_setzero_ps();
    for (std::size_t slot = 0; slot < influences.weights.size(); ++slot)
    {
        const float weight = influences.weights[slot];
        if (weight != 0.0f)
        {
            const auto& transform = palette[influences.joints[slot]];
            const __m128 amount = _mm_set1_ps(weight);
            const __m128 point = _mm_add_ps(multiplyDirection(transform.position, vertex.position),
                _mm_loadu_ps(glm::value_ptr(transform.position) + 12));
            position = _mm_add_ps(position, _mm_mul_ps(point, amount));
            normal = _mm_add_ps(normal, _mm_mul_ps(multiplyDirection(transform.normal, vertex.normal), amount));
        }
    }
    glm::vec4 point;
    glm::vec4 direction;
    _mm_storeu_ps(glm::value_ptr(point), position);
    _mm_storeu_ps(glm::value_ptr(direction), normal);
    return {glm::vec3(point), unitNormal(glm::vec3(direction), vertex.normal)};
}
#endif
}

glm::mat3 normalTransform(const glm::mat4& transform)
{
    const glm::mat3 linear(transform);
    const float determinant = glm::determinant(linear);
    return determinant != 0.0f && std::isfinite(determinant) ? glm::inverseTranspose(linear) : linear;
}

void buildSkinPalette(const Skeleton& skeleton, const std::vector<RigJoint>& joints, SkinPalette& palette)
{
    palette.resize(joints.size());
    for (std::size_t index = 0; index < joints.size(); ++index)
    {
        const auto& joint = joints[index];
        // O resultado já está no espaço da cena, inclusive para skins instanciadas.
        palette[index].position = skeleton.poseGlobal(joint.node) * joint.inverseBind;
        palette[index].normal = glm::mat4(normalTransform(palette[index].position));
    }
}

void skinVertices(const RigMesh& mesh, const SkinPalette& palette, std::vector<RigVertex>& output, SkinningPath path)
{
    output.resize(mesh.vertices.size());
    auto deform = skinScalar;
#if defined(__SSE2__) || defined(_M_X64)
    if (path == SkinningPath::Sse2)
    {
        deform = skinSse2;
    }
#else
    (void)path;
#endif
    for (std::size_t index = 0; index < mesh.vertices.size(); ++index)
    {
        output[index] = deform(mesh.vertices[index], mesh.influences[index], palette);
    }
}
