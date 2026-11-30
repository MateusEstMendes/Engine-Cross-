#include "rig_document.hpp"

#define CGLTF_IMPLEMENTATION
#include <cgltf.h>

#include <glm/geometric.hpp>
#include <glm/gtc/type_ptr.hpp>

#include <algorithm>
#include <cmath>
#include <fstream>
#include <limits>
#include <memory>
#include <stdexcept>
#include <utility>

namespace
{
void require(bool condition, const char* message)
{
    if (!condition)
    {
        throw std::runtime_error(message);
    }
}

SkeletonNodeId nodeId(const cgltf_data& data, const cgltf_node* node)
{
    return static_cast<SkeletonNodeId>(node - data.nodes);
}

std::string readName(char* name, std::string fallback)
{
    if (!name || !*name)
    {
        return fallback;
    }
    const auto length = cgltf_decode_string(name);
    return std::string(name, length);
}

void readFloats(const cgltf_accessor& accessor, std::size_t index, float* result, std::size_t count)
{
    require(cgltf_accessor_read_float(&accessor, index, result, count), "Não foi possível ler um accessor.");
    for (std::size_t component = 0; component < count; ++component)
    {
        require(std::isfinite(result[component]), "O arquivo contém valores não finitos.");
    }
}

std::vector<const cgltf_node*> sceneNodes(const cgltf_scene& scene)
{
    std::vector<const cgltf_node*> nodes;
    for (std::size_t root = 0; root < scene.nodes_count; ++root)
    {
        nodes.push_back(scene.nodes[root]);
    }
    for (std::size_t index = 0; index < nodes.size(); ++index)
    {
        const auto* node = nodes[index];
        for (std::size_t child = 0; child < node->children_count; ++child)
        {
            nodes.push_back(node->children[child]);
        }
    }
    return nodes;
}

std::vector<SkeletonNode> readHierarchy(const cgltf_data& data, const std::vector<const cgltf_node*>& active)
{
    std::vector<SkeletonNode> nodes;
    nodes.reserve(active.size());
    for (const cgltf_node* node : active)
    {
        const auto id = nodeId(data, node);
        SkeletonNode definition{id, readName(node->name, "Nó " + std::to_string(id)), std::nullopt};
        if (node->parent)
        {
            definition.parent = nodeId(data, node->parent);
        }
        cgltf_node_transform_local(node, glm::value_ptr(definition.restLocal));
        const float* values = glm::value_ptr(definition.restLocal);
        for (int component = 0; component < 16; ++component)
        {
            require(std::isfinite(values[component]), "Transformação de nó não finita.");
        }
        nodes.push_back(std::move(definition));
    }
    return nodes;
}

std::vector<RigJoint> readSkin(const cgltf_data& data, const cgltf_skin& skin, const Skeleton& skeleton)
{
    require(skin.joints_count > 0, "Skin sem ossos.");
    std::vector<RigJoint> joints;
    joints.reserve(skin.joints_count);
    const auto* inverseBind = skin.inverse_bind_matrices;
    require(!inverseBind || (inverseBind->type == cgltf_type_mat4 && inverseBind->count >= skin.joints_count &&
        inverseBind->component_type == cgltf_component_type_r_32f), "Matrizes inversas de bind inválidas.");
    for (std::size_t index = 0; index < skin.joints_count; ++index)
    {
        RigJoint joint{nodeId(data, skin.joints[index])};
        try
        {
            skeleton.restGlobal(joint.node);
        }
        catch (const std::out_of_range&)
        {
            throw std::runtime_error("A skin referencia um osso fora da cena aberta.");
        }
        if (inverseBind)
        {
            readFloats(*inverseBind, index, glm::value_ptr(joint.inverseBind), 16);
        }
        joints.push_back(joint);
    }
    return joints;
}

void makeFlatNormals(RigMesh& mesh)
{
    std::vector<RigVertex> flatVertices;
    std::vector<VertexInfluences> flatInfluences;
    flatVertices.reserve(mesh.indices.size());
    if (mesh.skin)
    {
        flatInfluences.reserve(mesh.indices.size());
    }
    for (std::size_t triangle = 0; triangle < mesh.indices.size(); triangle += 3)
    {
        const auto a = mesh.vertices[mesh.indices[triangle]].position;
        const auto b = mesh.vertices[mesh.indices[triangle + 1]].position;
        const auto c = mesh.vertices[mesh.indices[triangle + 2]].position;
        const auto cross = glm::cross(b - a, c - a);
        const float length = glm::length(cross);
        const auto normal = length > 0.0f ? cross / length : glm::vec3(0, 1, 0);
        for (std::size_t corner = triangle; corner < triangle + 3; ++corner)
        {
            const auto index = mesh.indices[corner];
            flatVertices.push_back({mesh.vertices[index].position, normal});
            if (mesh.skin)
            {
                flatInfluences.push_back(mesh.influences[index]);
            }
            mesh.indices[corner] = static_cast<std::uint32_t>(corner);
        }
    }
    mesh.vertices = std::move(flatVertices);
    mesh.influences = std::move(flatInfluences);
}

RigMesh readPrimitive(const cgltf_data& data, const cgltf_node& node, const cgltf_primitive& primitive)
{
    require(primitive.type == cgltf_primitive_type_triangles, "A malha precisa estar triangulada.");
    require(!primitive.has_draco_mesh_compression && primitive.targets_count == 0, "Draco e morph targets são incompatíveis.");
    RigMesh mesh{};
    mesh.node = nodeId(data, &node);
    if (node.skin)
    {
        mesh.skin = static_cast<std::size_t>(node.skin - data.skins);
    }
    if (primitive.material && primitive.material->has_pbr_metallic_roughness)
    {
        mesh.color = glm::make_vec3(primitive.material->pbr_metallic_roughness.base_color_factor);
    }
    require(!primitive.material || primitive.material->alpha_mode == cgltf_alpha_mode_opaque,
        "O editor aceita somente materiais opacos.");

    const auto* positions = cgltf_find_accessor(&primitive, cgltf_attribute_type_position, 0);
    const auto* normals = cgltf_find_accessor(&primitive, cgltf_attribute_type_normal, 0);
    const auto* joints = cgltf_find_accessor(&primitive, cgltf_attribute_type_joints, 0);
    const auto* weights = cgltf_find_accessor(&primitive, cgltf_attribute_type_weights, 0);
    for (std::size_t index = 0; index < primitive.attributes_count; ++index)
    {
        const auto& attribute = primitive.attributes[index];
        require((attribute.type != cgltf_attribute_type_joints && attribute.type != cgltf_attribute_type_weights) ||
            attribute.index == 0, "Use até quatro influências por vértice.");
    }
    require(positions && positions->type == cgltf_type_vec3 && positions->component_type == cgltf_component_type_r_32f &&
        positions->count <= std::numeric_limits<int>::max(), "Accessor POSITION inválido.");
    require(!normals || (normals->count == positions->count && normals->type == cgltf_type_vec3 &&
        normals->component_type == cgltf_component_type_r_32f), "Accessor NORMAL inválido.");
    if (mesh.skin)
    {
        require(joints && weights && joints->type == cgltf_type_vec4 && weights->type == cgltf_type_vec4 &&
            (joints->component_type == cgltf_component_type_r_8u || joints->component_type == cgltf_component_type_r_16u) &&
            (weights->component_type == cgltf_component_type_r_32f || (weights->normalized &&
                (weights->component_type == cgltf_component_type_r_8u || weights->component_type == cgltf_component_type_r_16u))) &&
            joints->count == positions->count && weights->count == positions->count, "Accessors JOINTS_0 ou WEIGHTS_0 inválidos.");
        mesh.influences.resize(positions->count);
    }

    mesh.vertices.resize(positions->count);
    for (std::size_t vertex = 0; vertex < positions->count; ++vertex)
    {
        readFloats(*positions, vertex, glm::value_ptr(mesh.vertices[vertex].position), 3);
        if (normals)
        {
            readFloats(*normals, vertex, glm::value_ptr(mesh.vertices[vertex].normal), 3);
        }
        if (mesh.skin)
        {
            auto& influence = mesh.influences[vertex];
            require(cgltf_accessor_read_uint(joints, vertex, influence.joints.data(), 4), "Não foi possível ler JOINTS_0.");
            readFloats(*weights, vertex, influence.weights.data(), 4);
            float sum = 0.0f;
            for (std::size_t slot = 0; slot < influence.weights.size(); ++slot)
            {
                const float weight = influence.weights[slot];
                require(influence.joints[slot] < node.skin->joints_count && weight >= 0.0f && weight <= 1.0f,
                    "Vínculo entre vértice e osso inválido.");
                sum += weight;
            }
            require(sum > 0.0f, "O vértice da skin tem peso total zero.");
            for (float& weight : influence.weights)
            {
                weight /= sum;
            }
        }
    }
    const auto* indices = primitive.indices;
    const std::size_t count = indices ? indices->count : positions->count;
    require(count > 0 && count % 3 == 0 && count <= std::numeric_limits<int>::max(), "Quantidade de índices inválida.");
    mesh.indices.reserve(count);
    for (std::size_t index = 0; index < count; ++index)
    {
        const std::size_t vertex = indices ? cgltf_accessor_read_index(indices, index) : index;
        require(vertex < mesh.vertices.size(), "Índice de vértice fora da malha.");
        mesh.indices.push_back(static_cast<std::uint32_t>(vertex));
    }
    if (!normals)
    {
        makeFlatNormals(mesh);
    }
    return mesh;
}

std::vector<AnimationClip> readAnimations(const cgltf_data& data, const std::vector<const cgltf_node*>& active)
{
    std::vector<bool> sceneMembership(data.nodes_count);
    for (const auto* node : active)
    {
        sceneMembership[nodeId(data, node)] = true;
    }
    std::vector<AnimationClip> clips;
    for (std::size_t animationIndex = 0; animationIndex < data.animations_count; ++animationIndex)
    {
        const auto& animation = data.animations[animationIndex];
        AnimationClip clip{readName(animation.name, "Clipe " + std::to_string(animationIndex + 1)), 0.0f, {}};
        std::unordered_map<SkeletonNodeId, std::size_t> trackIndices;
        for (std::size_t index = 0; index < animation.channels_count; ++index)
        {
            const auto& channel = animation.channels[index];
            if (!channel.target_node || !sceneMembership[nodeId(data, channel.target_node)])
            {
                continue;
            }
            const auto& node = *channel.target_node;
            require(!node.has_matrix && channel.sampler, "Canal de animação com nó matricial ou sem sampler.");
            AnimationProperty property;
            switch (channel.target_path)
            {
            case cgltf_animation_path_type_translation: property = AnimationProperty::Translation; break;
            case cgltf_animation_path_type_rotation: property = AnimationProperty::Rotation; break;
            case cgltf_animation_path_type_scale: property = AnimationProperty::Scale; break;
            default: throw std::runtime_error("A animação precisa usar canais de translação, rotação ou escala.");
            }
            const auto id = nodeId(data, &node);
            const auto entry = trackIndices.emplace(id, clip.tracks.size());
            if (entry.second)
            {
                clip.tracks.push_back({id, glm::make_vec3(node.translation), glm::make_vec4(node.rotation),
                    glm::make_vec3(node.scale)});
            }
            auto& destination = clip.tracks[entry.first->second].curves[static_cast<std::size_t>(property)];
            require(!destination, "O clipe contém dois canais para a mesma propriedade do nó.");

            const auto& sampler = *channel.sampler;
            const auto* times = sampler.input;
            const auto* values = sampler.output;
            AnimationInterpolation interpolation;
            switch (sampler.interpolation)
            {
            case cgltf_interpolation_type_step: interpolation = AnimationInterpolation::Step; break;
            case cgltf_interpolation_type_linear: interpolation = AnimationInterpolation::Linear; break;
            case cgltf_interpolation_type_cubic_spline: interpolation = AnimationInterpolation::CubicSpline; break;
            default: throw std::runtime_error("Interpolação de animação incompatível.");
            }
            const bool cubic = interpolation == AnimationInterpolation::CubicSpline;
            const bool rotation = property == AnimationProperty::Rotation;
            const std::size_t components = rotation ? 4 : 3;
            require(times && values && times->type == cgltf_type_scalar &&
                times->component_type == cgltf_component_type_r_32f &&
                values->component_type == cgltf_component_type_r_32f &&
                values->type == (rotation ? cgltf_type_vec4 : cgltf_type_vec3) &&
                values->count == times->count * (cubic ? 3 : 1) && (!cubic || times->count >= 2),
                "Accessors de animação inválidos.");
            AnimationCurve curve{interpolation, {}};
            curve.keys.reserve(times->count);
            for (std::size_t keyIndex = 0; keyIndex < times->count; ++keyIndex)
            {
                AnimationKey key{};
                readFloats(*times, keyIndex, &key.time, 1);
                require(key.time >= 0.0f && (curve.keys.empty() || key.time > curve.keys.back().time),
                    "Os tempos do clipe precisam estar em ordem crescente.");
                if (cubic)
                {
                    readFloats(*values, keyIndex * 3, glm::value_ptr(key.inTangent), components);
                    readFloats(*values, keyIndex * 3 + 1, glm::value_ptr(key.value), components);
                    readFloats(*values, keyIndex * 3 + 2, glm::value_ptr(key.outTangent), components);
                }
                else
                {
                    readFloats(*values, keyIndex, glm::value_ptr(key.value), components);
                }
                require(!rotation || std::abs(glm::dot(key.value, key.value) - 1.0f) <= 0.01f,
                    "Quaternion inválido no clipe.");
                curve.keys.push_back(key);
            }
            clip.duration = std::max(clip.duration, curve.keys.back().time);
            destination = std::move(curve);
        }
        if (!clip.tracks.empty())
        {
            clips.push_back(std::move(clip));
        }
    }
    return clips;
}

void validateGlb(cgltf_data& data, const cgltf_options& options)
{
    require(data.file_type == cgltf_file_type_glb, "Use um arquivo GLB 2.0.");
    require(data.extensions_required_count == 0, "O GLB exige uma extensão incompatível.");
    require(data.textures_count == 0, "Texturas ficam fora do subset GLB deste editor.");
    require(data.nodes_count <= std::numeric_limits<SkeletonNodeId>::max(), "O GLB contém nós demais.");
    for (std::size_t index = 0; index < data.buffers_count; ++index)
    {
        require(!data.buffers[index].uri, "O GLB precisa usar um buffer BIN interno.");
    }
    for (std::size_t index = 0; index < data.buffer_views_count; ++index)
    {
        const auto& view = data.buffer_views[index];
        require(!view.has_meshopt_compression && view.buffer && view.offset <= view.buffer->size &&
            view.size <= view.buffer->size - view.offset, "Buffer view inválida ou comprimida.");
    }
    for (std::size_t index = 0; index < data.accessors_count; ++index)
    {
        const auto& accessor = data.accessors[index];
        const auto element = cgltf_calc_size(accessor.type, accessor.component_type);
        require(!accessor.is_sparse && accessor.count && accessor.buffer_view && accessor.stride >= element && element,
            "Accessor inválido ou sparse.");
        const auto size = accessor.buffer_view->size;
        require(accessor.offset <= size && element <= size - accessor.offset &&
            accessor.count - 1 <= (size - accessor.offset - element) / accessor.stride, "Accessor fora do buffer.");
    }
    require(cgltf_load_buffers(&options, &data, nullptr) == cgltf_result_success &&
        (data.buffers_count == 0 || (data.buffers_count == 1 && data.buffers[0].data)),
        "Buffer BIN inválido ou ausente.");
    require(cgltf_validate(&data) == cgltf_result_success, "Estrutura glTF inválida.");
}
}

RigDocument importGlb(const std::filesystem::path& path)
{
    auto extension = path.extension().u8string();
    for (char& character : extension)
    {
        if (character >= 'A' && character <= 'Z')
        {
            character += 'a' - 'A';
        }
    }
    require(extension == ".glb", "Selecione um arquivo .glb.");
    std::ifstream file(path, std::ios::binary | std::ios::ate);
    require(file.is_open(), "Não foi possível abrir o arquivo.");
    const auto size = file.tellg();
    require(size > 0 && static_cast<std::uintmax_t>(size) <= std::numeric_limits<std::uint32_t>::max(), "Tamanho de GLB inválido.");
    std::vector<char> bytes(static_cast<std::size_t>(size));
    file.seekg(0);
    require(static_cast<bool>(file.read(bytes.data(), size)), "Não foi possível ler o arquivo.");
    cgltf_options options{};
    cgltf_data* parsed = nullptr;
    require(cgltf_parse(&options, bytes.data(), bytes.size(), &parsed) == cgltf_result_success, "Cabeçalho ou JSON GLB inválido.");
    const std::unique_ptr<cgltf_data, decltype(&cgltf_free)> data(parsed, cgltf_free);
    validateGlb(*data, options);
    const auto* scene = data->scene ? data->scene : data->scenes;
    require(scene && data->scenes_count, "O GLB não contém cenas.");
    const auto active = sceneNodes(*scene);
    RigDocument document{path.filename().u8string(), Skeleton(readHierarchy(*data, active)), {}, {},
        readAnimations(*data, active), std::nullopt};
    document.skins.resize(data->skins_count);
    for (const cgltf_node* node : active)
    {
        if (!node->mesh)
        {
            continue;
        }
        if (node->skin)
        {
            auto& joints = document.skins[static_cast<std::size_t>(node->skin - data->skins)];
            if (joints.empty())
            {
                joints = readSkin(*data, *node->skin, document.skeleton);
            }
        }
        for (std::size_t index = 0; index < node->mesh->primitives_count; ++index)
        {
            document.meshes.push_back(readPrimitive(*data, *node, node->mesh->primitives[index]));
        }
    }
    require(!document.meshes.empty(), "A cena aberta não contém malhas.");
    return document;
}
