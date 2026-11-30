#include "scene.hpp"

#include <SDL3/SDL.h>
#include <glm/ext/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>

#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <stdexcept>
#include <utility>

namespace
{
constexpr GLuint positionAttribute = 0;
constexpr GLuint normalAttribute = 1;
constexpr int gridRadius = 8;
constexpr GLsizei gridIndexCount = (2 * gridRadius + 1) * 4;
constexpr GLsizei cubeIndexCount = 6 * 6;
constexpr std::size_t cubeVertexCount = 6 * 4;

constexpr char vertexShaderSource[] = R"(#version 120
attribute vec3 aPosition;
attribute vec3 aNormal;
uniform mat4 uViewProjection;
uniform mat3 uNormalTransform;
varying vec3 vNormal;

void main()
{
    vNormal = uNormalTransform * aNormal;
    gl_Position = uViewProjection * vec4(aPosition, 1.0);
}
)";

constexpr char fragmentShaderSource[] = R"(#version 120
uniform vec3 uSurfaceColor;
varying vec3 vNormal;

void main()
{
    vec3 towardLight = normalize(vec3(-0.5, 0.9, 0.6));
    float diffuse = max(dot(vNormal / max(length(vNormal), 0.000001), towardLight), 0.0);
    gl_FragColor = vec4(uSurfaceColor * (0.28 + 0.72 * diffuse), 1.0);
}
)";

using Vertex = RigVertex;

void bindVertices(GLuint buffer)
{
    glBindBuffer(GL_ARRAY_BUFFER, buffer);
    glVertexAttribPointer(positionAttribute, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex),
        reinterpret_cast<const void*>(offsetof(Vertex, position)));
    glVertexAttribPointer(normalAttribute, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex),
        reinterpret_cast<const void*>(offsetof(Vertex, normal)));
}

struct SceneMesh
{
    std::array<Vertex, gridIndexCount + cubeVertexCount> vertices;
    std::array<GLushort, gridIndexCount + cubeIndexCount> indices;
};

struct CubeFace
{
    glm::vec3 normal;
    std::array<GLushort, 4> corners;
};

SceneMesh makeSceneMesh()
{
    SceneMesh mesh;
    const auto radius = static_cast<float>(gridRadius);
    const glm::vec3 up(0.0f, 1.0f, 0.0f);
    std::size_t nextVertex = 0;
    for (int line = -gridRadius; line <= gridRadius; ++line)
    {
        const auto coordinate = static_cast<float>(line);
        mesh.vertices[nextVertex++] = {{-radius, 0.0f, coordinate}, up};
        mesh.vertices[nextVertex++] = {{radius, 0.0f, coordinate}, up};
        mesh.vertices[nextVertex++] = {{coordinate, 0.0f, -radius}, up};
        mesh.vertices[nextVertex++] = {{coordinate, 0.0f, radius}, up};
    }
    for (GLushort index = 0; index < gridIndexCount; ++index)
    {
        mesh.indices[index] = index;
    }

    constexpr std::array<glm::vec3, 8> corners{{
        {-0.5f, 0.0f, -0.5f}, {0.5f, 0.0f, -0.5f}, {0.5f, 1.0f, -0.5f}, {-0.5f, 1.0f, -0.5f},
        {-0.5f, 0.0f, 0.5f}, {0.5f, 0.0f, 0.5f}, {0.5f, 1.0f, 0.5f}, {-0.5f, 1.0f, 0.5f},
    }};
    constexpr std::array<CubeFace, 6> faces{{
        {{0, 0, -1}, {1, 0, 3, 2}},
        {{0, 0, 1}, {4, 5, 6, 7}},
        {{-1, 0, 0}, {0, 4, 7, 3}},
        {{1, 0, 0}, {5, 1, 2, 6}},
        {{0, -1, 0}, {0, 1, 5, 4}},
        {{0, 1, 0}, {7, 6, 2, 3}},
    }};
    constexpr std::array<GLushort, 6> faceIndices{0, 1, 2, 0, 2, 3};

    // Cada face tem seus próprios vértices para manter a normal constante.
    std::size_t nextIndex = gridIndexCount;
    for (const auto& face : faces)
    {
        const auto baseVertex = static_cast<GLushort>(nextVertex);
        for (const auto corner : face.corners)
        {
            mesh.vertices[nextVertex++] = {corners[corner], face.normal};
        }
        for (const auto index : faceIndices)
        {
            mesh.indices[nextIndex++] = static_cast<GLushort>(baseVertex + index);
        }
    }
    return mesh;
}

GLuint compileShader(GLenum type, const char* source, const char* label)
{
    const GLuint shader = glCreateShader(type);
    if (shader == 0)
    {
        SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "Falha ao criar o shader %s", label);
        return 0;
    }

    glShaderSource(shader, 1, &source, nullptr);
    glCompileShader(shader);
    GLint compiled = GL_FALSE;
    glGetShaderiv(shader, GL_COMPILE_STATUS, &compiled);
    if (compiled == GL_TRUE)
    {
        return shader;
    }

    char log[1024]{};
    glGetShaderInfoLog(shader, sizeof(log), nullptr, log);
    SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "Falha ao compilar o shader %s: %s", label, log);
    glDeleteShader(shader);
    return 0;
}

GLuint createProgram()
{
    const GLuint vertexShader = compileShader(GL_VERTEX_SHADER, vertexShaderSource, "de vértices");
    if (vertexShader == 0)
    {
        return 0;
    }
    const GLuint fragmentShader = compileShader(GL_FRAGMENT_SHADER, fragmentShaderSource, "de fragmentos");
    if (fragmentShader == 0)
    {
        glDeleteShader(vertexShader);
        return 0;
    }

    const GLuint program = glCreateProgram();
    if (program != 0)
    {
        glAttachShader(program, vertexShader);
        glAttachShader(program, fragmentShader);
        glBindAttribLocation(program, positionAttribute, "aPosition");
        glBindAttribLocation(program, normalAttribute, "aNormal");
        glLinkProgram(program);
        glDetachShader(program, vertexShader);
        glDetachShader(program, fragmentShader);
    }
    glDeleteShader(vertexShader);
    glDeleteShader(fragmentShader);
    if (program == 0)
    {
        SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "Falha ao criar o programa GLSL");
        return 0;
    }

    GLint linked = GL_FALSE;
    glGetProgramiv(program, GL_LINK_STATUS, &linked);
    if (linked == GL_TRUE)
    {
        return program;
    }

    char log[1024]{};
    glGetProgramInfoLog(program, sizeof(log), nullptr, log);
    SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "Falha ao vincular o programa GLSL: %s", log);
    glDeleteProgram(program);
    return 0;
}
}

struct Scene::DocumentResources
{
    struct MeshBuffers
    {
        GLuint vertices = 0;
        GLuint indices = 0;
        std::vector<Vertex> deformed;
    };

    explicit DocumentResources(RigDocument source)
        : document(std::move(source)), buffers(document.meshes.size()), palettes(document.skins.size()),
          animation(document.skeleton, document.clips), poseHistory(document.skeleton),
          poseTools(document.skeleton, poseHistory)
    {
        if (document.native)
        {
            for (const auto& bone : document.native->bones)
            {
                boneIds.insert(bone.id);
            }
            auto& chains = document.native->ikChains;
            chains.erase(std::remove_if(chains.begin(), chains.end(), [this](const TwoBoneChain& chain) {
                return !validTwoBoneChain(document.skeleton, chain);
            }), chains.end());
        }
        for (const auto& skin : document.skins)
        {
            for (const auto& joint : skin)
            {
                boneIds.insert(joint.node);
            }
        }
    }

    ~DocumentResources()
    {
        // A cena destrói os buffers enquanto o contexto ainda está ativo.
        for (const MeshBuffers& mesh : buffers)
        {
            const GLuint names[]{mesh.vertices, mesh.indices};
            glDeleteBuffers(2, names);
        }
    }

    void deform(SkinningPath path)
    {
        for (std::size_t index = 0; index < palettes.size(); ++index)
        {
            buildSkinPalette(document.skeleton, document.skins[index], palettes[index]);
        }
        for (std::size_t index = 0; index < buffers.size(); ++index)
        {
            const auto& mesh = document.meshes[index];
            if (mesh.skin)
            {
                skinVertices(mesh, palettes[*mesh.skin], buffers[index].deformed, path);
            }
        }
        uploadedRevision = document.skeleton.poseRevision();
    }

    RigDocument document;
    std::vector<TwoBoneChain> importedIkChains;
    std::vector<TwoBoneChain>& ikChains() { return document.native ? document.native->ikChains : importedIkChains; }
    std::vector<MeshBuffers> buffers;
    std::vector<SkinPalette> palettes;
    AnimationPlayer animation;
    PoseHistory poseHistory;
    PoseTools poseTools;
    std::optional<std::uint64_t> poseClipRevision;
    bool poseMode = false;
    std::optional<std::uint64_t> uploadedRevision;
    std::unordered_set<SkeletonNodeId> boneIds;
    std::vector<BoneWire> boneWires;
    std::optional<SkeletonNodeId> selectedBone;
};

Scene::Scene() = default;

Scene::~Scene()
{
    const GLuint buffers[]{vertexBuffer_, indexBuffer_};
    glDeleteBuffers(2, buffers);
    if (program_ != 0)
    {
        glDeleteProgram(program_);
    }
}

bool Scene::openGlb(const std::string& path, std::string& diagnostic)
{
    try
    {
        replaceDocument(importGlb(std::filesystem::u8path(path)));
        diagnostic.clear();
        return true;
    }
    catch (const std::exception& error)
    {
        diagnostic = error.what();
        return false;
    }
}

bool Scene::setNativeRig(NativeRig rig, std::optional<SkeletonNodeId> selection, std::string& diagnostic)
{
    try
    {
        replaceDocument(buildNativeDocument(std::move(rig)));
        selectBone(selection);
        diagnostic.clear();
        return true;
    }
    catch (const std::exception& error)
    {
        diagnostic = error.what();
        return false;
    }
}

const RigDocument* Scene::document() const
{
    return document_ ? &document_->document : nullptr;
}

AnimationPlayer* Scene::animation()
{
    return document_ && !document_->poseMode && !document_->document.clips.empty()
        ? &document_->animation : nullptr;
}

void Scene::setPoseMode(bool enabled)
{
    if (!document_ || enabled == document_->poseMode)
    {
        return;
    }
    if (enabled)
    {
        const auto revision = document_->animation.revision();
        if (document_->poseClipRevision != revision)
        {
            document_->poseHistory.clear();
            document_->poseClipRevision = revision;
        }
        document_->animation.pause();
    }
    else
    {
        document_->poseHistory.cancel();
        document_->animation.resetOnNextSample();
    }
    document_->poseMode = enabled;
}

PoseHistory* Scene::poseHistory()
{
    return document_ && document_->poseMode ? &document_->poseHistory : nullptr;
}

PoseTools* Scene::poseTools()
{
    return document_ && document_->poseMode ? &document_->poseTools : nullptr;
}

const std::vector<TwoBoneChain>& Scene::ikChains() const
{
    static const std::vector<TwoBoneChain> empty;
    return document_ ? document_->ikChains() : empty;
}

bool Scene::configureIkChain(const TwoBoneChain& chain)
{
    if (!isBone(chain.end) || !validTwoBoneChain(document_->document.skeleton, chain))
    {
        return false;
    }
    removeIkChain(chain.end);
    document_->ikChains().push_back(chain);
    return true;
}

void Scene::removeIkChain(SkeletonNodeId end)
{
    if (document_)
    {
        auto& chains = document_->ikChains();
        chains.erase(std::remove_if(chains.begin(), chains.end(), [end](const TwoBoneChain& chain) {
            return chain.end == end;
        }), chains.end());
    }
}

bool Scene::isBone(SkeletonNodeId node) const
{
    return document_ && document_->boneIds.count(node);
}

bool Scene::canTranslateFk(SkeletonNodeId node) const
{
    if (!isBone(node))
    {
        return false;
    }
    const auto& rig = document_->document.native;
    if (!rig)
    {
        return true;
    }
    const auto& bone = rig->bone(node);
    return !bone.parent || !bone.connectedToParent;
}

std::optional<SkeletonNodeId> Scene::selectedBone() const
{
    return document_ ? document_->selectedBone : std::nullopt;
}

void Scene::selectBone(std::optional<SkeletonNodeId> bone)
{
    if (document_ && (!bone || isBone(*bone)))
    {
        document_->selectedBone = bone;
    }
}

void Scene::updateBoneWires()
{
    if (document_)
    {
        buildBoneWires(document_->document.skeleton, document_->boneIds, document_->boneWires);
    }
}

const std::vector<BoneWire>& Scene::boneWires() const
{
    static const std::vector<BoneWire> empty;
    return document_ ? document_->boneWires : empty;
}

void Scene::setSkinningPath(SkinningPath path)
{
    skinningPath_ = path;
    if (document_)
    {
        document_->uploadedRevision.reset();
    }
}

double Scene::updateGeometry()
{
    if (!document_ || document_->palettes.empty() ||
        document_->uploadedRevision == document_->document.skeleton.poseRevision())
    {
        return 0.0;
    }
    const auto start = std::chrono::steady_clock::now();
    document_->deform(skinningPath_);
    const auto end = std::chrono::steady_clock::now();
    // A deformação e o upload terminam antes do desenho da viewport.
    for (const auto& mesh : document_->buffers)
    {
        if (!mesh.deformed.empty())
        {
            glBindBuffer(GL_ARRAY_BUFFER, mesh.vertices);
            glBufferSubData(GL_ARRAY_BUFFER, 0, mesh.deformed.size() * sizeof(Vertex), mesh.deformed.data());
        }
    }
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    return std::chrono::duration<double, std::milli>(end - start).count();
}

void Scene::replaceDocument(RigDocument document)
{
    auto candidate = std::make_unique<DocumentResources>(std::move(document));
    candidate->deform(skinningPath_);
    for (std::size_t index = 0; index < candidate->buffers.size(); ++index)
    {
        auto& buffers = candidate->buffers[index];
        const auto& mesh = candidate->document.meshes[index];
        const auto& vertices = mesh.skin ? buffers.deformed : mesh.vertices;
        glGenBuffers(1, &buffers.vertices);
        glGenBuffers(1, &buffers.indices);
        glBindBuffer(GL_ARRAY_BUFFER, buffers.vertices);
        glBufferData(GL_ARRAY_BUFFER, vertices.size() * sizeof(Vertex), vertices.data(),
            mesh.skin ? GL_DYNAMIC_DRAW : GL_STATIC_DRAW);
        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, buffers.indices);
        glBufferData(GL_ELEMENT_ARRAY_BUFFER, mesh.indices.size() * sizeof(std::uint32_t),
            mesh.indices.data(), GL_STATIC_DRAW);
        glBindBuffer(GL_ARRAY_BUFFER, 0);
        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0);
        if (glGetError() != GL_NO_ERROR || !buffers.vertices || !buffers.indices)
        {
            throw std::runtime_error("Falha ao carregar a malha no OpenGL.");
        }
    }
    // Só libera o documento anterior depois que todos os buffers novos estiverem prontos.
    document_ = std::move(candidate);
    ++documentRevision_;
}

bool Scene::initialize()
{
    program_ = createProgram();
    if (program_ == 0)
    {
        return false;
    }
    viewProjectionLocation_ = glGetUniformLocation(program_, "uViewProjection");
    surfaceColorLocation_ = glGetUniformLocation(program_, "uSurfaceColor");
    normalTransformLocation_ = glGetUniformLocation(program_, "uNormalTransform");
    if (viewProjectionLocation_ < 0 || surfaceColorLocation_ < 0 || normalTransformLocation_ < 0)
    {
        SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "Uniforms da cena indisponíveis");
        return false;
    }

    const SceneMesh mesh = makeSceneMesh();
    glGenBuffers(1, &vertexBuffer_);
    glGenBuffers(1, &indexBuffer_);
    if (vertexBuffer_ == 0 || indexBuffer_ == 0)
    {
        SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "Falha ao criar os buffers da cena");
        return false;
    }
    glBindBuffer(GL_ARRAY_BUFFER, vertexBuffer_);
    glBufferData(GL_ARRAY_BUFFER, sizeof(mesh.vertices), mesh.vertices.data(), GL_STATIC_DRAW);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, indexBuffer_);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, sizeof(mesh.indices), mesh.indices.data(), GL_STATIC_DRAW);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0);
    glBindBuffer(GL_ARRAY_BUFFER, 0);

    const GLenum error = glGetError();
    if (error != GL_NO_ERROR)
    {
        SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "Falha ao carregar a malha da cena (OpenGL 0x%04X)", error);
        return false;
    }
    return true;
}

void Scene::draw(const glm::mat4& view, int pixelWidth, int pixelHeight) const
{
    const glm::mat4 viewProjection = sceneViewProjection(view, pixelWidth, pixelHeight);

    glViewport(0, 0, pixelWidth, pixelHeight);
    glEnable(GL_DEPTH_TEST);
    glClearColor(0.10f, 0.12f, 0.15f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    glUseProgram(program_);
    glUniformMatrix4fv(viewProjectionLocation_, 1, GL_FALSE, glm::value_ptr(viewProjection));
    const glm::mat3 identityNormal(1.0f);
    glUniformMatrix3fv(normalTransformLocation_, 1, GL_FALSE, glm::value_ptr(identityNormal));
    glEnableVertexAttribArray(positionAttribute);
    glEnableVertexAttribArray(normalAttribute);
    bindVertices(vertexBuffer_);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, indexBuffer_);

    if (!document_)
    {
        const auto cubeIndexOffset = gridIndexCount * sizeof(GLushort);
        glUniform3f(surfaceColorLocation_, 0.94f, 0.55f, 0.25f);
        glDrawElements(GL_TRIANGLES, cubeIndexCount, GL_UNSIGNED_SHORT,
            reinterpret_cast<const void*>(cubeIndexOffset));
    }
    glUniform3f(surfaceColorLocation_, 0.32f, 0.39f, 0.48f);
    glDrawElements(GL_LINES, gridIndexCount, GL_UNSIGNED_SHORT, nullptr);
    if (document_)
    {
        for (std::size_t index = 0; index < document_->buffers.size(); ++index)
        {
            const auto& buffers = document_->buffers[index];
            const auto& mesh = document_->document.meshes[index];
            // Peças rígidas conservam o VBO local e seguem o nó por uma matriz de modelo.
            const glm::mat4 model = mesh.skin ? glm::mat4(1.0f) : document_->document.skeleton.poseGlobal(mesh.node);
            const glm::mat4 meshProjection = viewProjection * model;
            const glm::mat3 normals = mesh.skin ? identityNormal : normalTransform(model);
            glUniformMatrix4fv(viewProjectionLocation_, 1, GL_FALSE, glm::value_ptr(meshProjection));
            glUniformMatrix3fv(normalTransformLocation_, 1, GL_FALSE, glm::value_ptr(normals));
            bindVertices(buffers.vertices);
            glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, buffers.indices);
            glUniform3fv(surfaceColorLocation_, 1, glm::value_ptr(mesh.color));
            glDrawElements(GL_TRIANGLES, static_cast<GLsizei>(mesh.indices.size()), GL_UNSIGNED_INT, nullptr);
        }
    }

    glDisableVertexAttribArray(normalAttribute);
    glDisableVertexAttribArray(positionAttribute);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    glUseProgram(0);

    if (!boneWires().empty())
    {
        // Preserva a cor da malha e resolve a profundidade somente entre ossos.
        glClear(GL_DEPTH_BUFFER_BIT);
        glPushAttrib(GL_ENABLE_BIT | GL_CURRENT_BIT | GL_TRANSFORM_BIT);
        glDisable(GL_TEXTURE_2D);
        glMatrixMode(GL_PROJECTION);
        glPushMatrix();
        glLoadMatrixf(glm::value_ptr(viewProjection));
        glMatrixMode(GL_MODELVIEW);
        glPushMatrix();
        glLoadIdentity();
        glBegin(GL_LINES);
        for (const auto& wire : boneWires())
        {
            if (selectedBone() == wire.id)
            {
                glColor3f(1.0f, 0.75f, 0.18f);
            }
            else
            {
                glColor3f(0.62f, 0.88f, 1.0f);
            }
            for (const auto& edge : boneEdges)
            {
                glVertex3fv(glm::value_ptr(wire.points[edge[0]]));
                glVertex3fv(glm::value_ptr(wire.points[edge[1]]));
            }
        }
        glEnd();
        glPopMatrix();
        glMatrixMode(GL_PROJECTION);
        glPopMatrix();
        glPopAttrib();
    }
}
