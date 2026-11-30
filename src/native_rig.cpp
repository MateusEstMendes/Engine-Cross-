#include "native_rig.hpp"
#include "rig_document.hpp"

#include <glm/ext/matrix_transform.hpp>
#include <glm/gtc/constants.hpp>
#include <glm/gtc/quaternion.hpp>

#include <algorithm>
#include <cmath>
#include <limits>
#include <stdexcept>
#include <utility>

namespace
{
bool finite(const glm::vec3& value)
{
    return std::isfinite(value.x) && std::isfinite(value.y) && std::isfinite(value.z);
}

void appendVertex(RigMesh& mesh, const NativeAttachment& attachment, const glm::vec3& point, const glm::vec3& normal)
{
    mesh.indices.push_back(static_cast<std::uint32_t>(mesh.vertices.size()));
    mesh.vertices.push_back({point * attachment.size + attachment.offset, glm::normalize(normal / attachment.size)});
}

void appendTriangle(RigMesh& mesh, const NativeAttachment& attachment,
    const glm::vec3& a, const glm::vec3& b, const glm::vec3& c)
{
    const glm::vec3 normal = glm::normalize(glm::cross(b - a, c - a));
    appendVertex(mesh, attachment, a, normal);
    appendVertex(mesh, attachment, b, normal);
    appendVertex(mesh, attachment, c, normal);
}

void makeBlock(RigMesh& mesh, const NativeAttachment& attachment)
{
    constexpr std::array<glm::vec3, 8> corners{{
        {-0.5f, -0.5f, -0.5f}, {0.5f, -0.5f, -0.5f}, {0.5f, 0.5f, -0.5f}, {-0.5f, 0.5f, -0.5f},
        {-0.5f, -0.5f, 0.5f}, {0.5f, -0.5f, 0.5f}, {0.5f, 0.5f, 0.5f}, {-0.5f, 0.5f, 0.5f}
    }};
    constexpr std::array<std::array<int, 4>, 6> faces{{
        {1, 0, 3, 2}, {4, 5, 6, 7}, {0, 4, 7, 3}, {5, 1, 2, 6}, {3, 7, 6, 2}, {0, 1, 5, 4}
    }};
    for (const auto& face : faces)
    {
        appendTriangle(mesh, attachment, corners[face[0]], corners[face[1]], corners[face[2]]);
        appendTriangle(mesh, attachment, corners[face[0]], corners[face[2]], corners[face[3]]);
    }
}

void makeBlade(RigMesh& mesh, const NativeAttachment& attachment)
{
    constexpr std::array<glm::vec3, 4> base{{
        {-0.5f, 0.5f, 0.0f}, {-0.5f, 0.0f, 0.5f}, {-0.5f, -0.5f, 0.0f}, {-0.5f, 0.0f, -0.5f}
    }};
    for (std::size_t index = 0; index < base.size(); ++index)
    {
        const auto& a = base[index];
        const auto& b = base[(index + 1) % base.size()];
        const glm::vec3 nextA(0.25f, a.y * 0.7f, a.z);
        const glm::vec3 nextB(0.25f, b.y * 0.7f, b.z);
        appendTriangle(mesh, attachment, a, b, nextB);
        appendTriangle(mesh, attachment, a, nextB, nextA);
        appendTriangle(mesh, attachment, nextA, nextB, {0.5f, 0.0f, 0.0f});
    }
    appendTriangle(mesh, attachment, base[0], base[2], base[1]);
    appendTriangle(mesh, attachment, base[0], base[3], base[2]);
}

void makeCapsule(RigMesh& mesh, const NativeAttachment& attachment)
{
    constexpr int capSteps = 5;
    constexpr int sides = 12;
    constexpr int ringCount = 2 * (capSteps + 1);
    for (int ring = 0; ring < ringCount; ++ring)
    {
        const bool right = ring > capSteps;
        const int step = right ? ring - capSteps - 1 : ring - capSteps;
        const float latitude = glm::half_pi<float>() * step / capSteps;
        for (int side = 0; side < sides; ++side)
        {
            const float angle = glm::two_pi<float>() * side / sides;
            const glm::vec3 normal(std::sin(latitude), std::cos(latitude) * std::cos(angle),
                std::cos(latitude) * std::sin(angle));
            const glm::vec3 point = glm::vec3(right ? 0.25f : -0.25f, 0.0f, 0.0f) +
                normal * glm::vec3(0.25f, 0.5f, 0.5f);
            const auto adjustedNormal = glm::normalize(normal * glm::vec3(2.0f, 1.0f, 1.0f) / attachment.size);
            mesh.vertices.push_back({point * attachment.size + attachment.offset, adjustedNormal});
        }
    }
    for (std::uint32_t ring = 0; ring + 1 < ringCount; ++ring)
    {
        for (std::uint32_t side = 0; side < sides; ++side)
        {
            const auto a = ring * sides + side;
            const auto b = ring * sides + (side + 1) % sides;
            if (ring > 0)
            {
                mesh.indices.insert(mesh.indices.end(), {a, b, a + sides});
            }
            if (ring + 2 < ringCount)
            {
                mesh.indices.insert(mesh.indices.end(), {b, b + sides, a + sides});
            }
        }
    }
}
}

glm::mat4 NativeTransform::matrix() const
{
    if (!finite(translation) || !finite(rotationDegrees) || !finite(scale))
    {
        throw std::invalid_argument("Use transformações locais finitas.");
    }
    return glm::scale(glm::translate(glm::mat4(1.0f), translation) *
        glm::mat4_cast(glm::quat(glm::radians(rotationDegrees))), scale);
}

SkeletonNodeId NativeRig::addBone(std::optional<SkeletonNodeId> parent)
{
    if (parent)
    {
        bone(*parent);
    }
    if (nextId_ == std::numeric_limits<SkeletonNodeId>::max())
    {
        throw std::invalid_argument("O rig atingiu o limite de IDs.");
    }
    const auto id = nextId_++;
    NativeTransform transform;
    transform.translation = parent ? glm::vec3(0.7f, 0, 0) : glm::vec3(0, 1.0f, 0);
    bones.push_back({id, "Osso " + std::to_string(id + 1), parent, transform});
    return id;
}

const NativeBone& NativeRig::bone(SkeletonNodeId id) const
{
    const auto entry = std::find_if(bones.begin(), bones.end(), [id](const NativeBone& bone) { return bone.id == id; });
    if (entry == bones.end())
    {
        throw std::invalid_argument("Osso inexistente.");
    }
    return *entry;
}

NativeBone& NativeRig::bone(SkeletonNodeId id)
{
    return const_cast<NativeBone&>(std::as_const(*this).bone(id));
}

RigDocument buildNativeDocument(NativeRig rig)
{
    std::vector<SkeletonNode> nodes;
    nodes.reserve(rig.bones.size());
    for (const auto& bone : rig.bones)
    {
        if (bone.name.find_first_not_of(" \t\r\n") == std::string::npos)
        {
            throw std::invalid_argument("Informe um nome para o osso.");
        }
        nodes.push_back({bone.id, bone.name, bone.parent, bone.local.matrix()});
    }
    RigDocument document{rig.name, Skeleton(std::move(nodes)), {}, {}, {}, std::nullopt};
    document.meshes.reserve(rig.attachments.size());
    for (const auto& attachment : rig.attachments)
    {
        rig.bone(attachment.bone);
        if (!finite(attachment.size) || !finite(attachment.offset) ||
            attachment.size.x <= 0 || attachment.size.y <= 0 || attachment.size.z <= 0)
        {
            throw std::invalid_argument("Use dimensões positivas e deslocamento finito.");
        }
        RigMesh mesh{};
        mesh.node = attachment.bone;
        mesh.color = attachment.color;
        switch (attachment.shape)
        {
        case AttachmentShape::Block: makeBlock(mesh, attachment); break;
        case AttachmentShape::Blade: makeBlade(mesh, attachment); break;
        case AttachmentShape::Capsule: makeCapsule(mesh, attachment); break;
        }
        document.meshes.push_back(std::move(mesh));
    }
    document.native = std::move(rig);
    return document;
}

NativeRig armWithSword()
{
    NativeRig rig;
    rig.name = "Braço com espada";
    const auto arm = rig.addBone(std::nullopt);
    const auto forearm = rig.addBone(arm);
    const auto hand = rig.addBone(forearm);
    rig.ikChains.push_back({arm, forearm, hand});
    rig.bone(arm) = {arm, "Braço", std::nullopt, {{-1.45f, 1.35f, 0.0f}, {0, 0, -12}, {1, 1, 1}}};
    rig.bone(forearm) = {forearm, "Antebraço", arm, {{0.90f, 0, 0}, {0, 0, 34}, {1, 1, 1}}, true};
    rig.bone(hand) = {hand, "Mão", forearm, {{0.78f, 0, 0}, {0, 0, -8}, {1, 1, 1}}, true};
    rig.attachments = {
        {arm, AttachmentShape::Capsule, {0.40f, 0, 0}, {1.15f, 0.45f, 0.46f}, {0.23f, 0.45f, 0.69f}},
        {forearm, AttachmentShape::Block, {0.38f, 0, 0}, {0.84f, 0.35f, 0.37f}, {0.32f, 0.55f, 0.78f}},
        {hand, AttachmentShape::Block, {0.08f, 0, 0}, {0.27f, 0.23f, 0.30f}, {0.23f, 0.45f, 0.69f}},
        {hand, AttachmentShape::Block, {0.23f, 0, 0}, {0.10f, 0.60f, 0.22f}, {0.80f, 0.57f, 0.24f}},
        {hand, AttachmentShape::Blade, {0.92f, 0, 0}, {1.34f, 0.32f, 0.16f}, {0.75f, 0.87f, 0.95f}},
    };
    return rig;
}

const char* attachmentShapeName(AttachmentShape shape)
{
    switch (shape)
    {
    case AttachmentShape::Block: return "Bloco";
    case AttachmentShape::Blade: return "Lâmina";
    case AttachmentShape::Capsule: return "Cápsula";
    }
    return "";
}
