#include "scene.hpp"

#include <SDL3/SDL.h>
#include <glm/ext/matrix_clip_space.hpp>
#include <glm/ext/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <glm/gtc/matrix_inverse.hpp>

#include <array>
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
varying vec3 vNormal;

void main()
{
    vNormal = aNormal;
    gl_Position = uViewProjection * vec4(aPosition, 1.0);
}
)";

constexpr char fragmentShaderSource[] = R"(#version 120
uniform vec3 uSurfaceColor;
varying vec3 vNormal;

void main()
{
    vec3 towardLight = normalize(vec3(-0.5, 0.9, 0.6));
    float diffuse = max(dot(normalize(vNormal), towardLight), 0.0);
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

std::vector<Vertex> restVertices(const RigDocument& document, const RigMesh& mesh)
{
    auto vertices = mesh.vertices;
    if (!mesh.skin)
    {
        const auto& transform = document.skeleton.restGlobal(mesh.node);
        const auto normals = glm::inverseTranspose(glm::mat3(transform));
        for (auto& vertex : vertices)
        {
            vertex.position = glm::vec3(transform * glm::vec4(vertex.position, 1.0f));
            vertex.normal = normals * vertex.normal;
        }
        return vertices;
    }

    // A matriz global do osso leva o vértice diretamente ao espaço da cena.
    std::vector<glm::mat4> palette;
    for (const auto& joint : document.skins[*mesh.skin])
    {
        palette.push_back(document.skeleton.restGlobal(joint.node) * joint.inverseBind);
    }
    for (std::size_t index = 0; index < vertices.size(); ++index)
    {
        glm::mat4 transform(0.0f);
        const auto& influence = mesh.influences[index];
        for (std::size_t slot = 0; slot < influence.weights.size(); ++slot)
        {
            transform += palette[influence.joints[slot]] * influence.weights[slot];
        }
        auto& vertex = vertices[index];
        vertex.position = glm::vec3(transform * glm::vec4(vertex.position, 1.0f));
        const glm::mat3 linear(transform);
        if (glm::determinant(linear) != 0.0f)
        {
            vertex.normal = glm::inverseTranspose(linear) * vertex.normal;
        }
    }
    return vertices;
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
    };

    explicit DocumentResources(RigDocument source)
        : document(std::move(source)), buffers(document.meshes.size()), animation(document.skeleton, document.clips)
    {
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

    RigDocument document;
    std::vector<MeshBuffers> buffers;
    AnimationPlayer animation;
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

const RigDocument* Scene::document() const
{
    return document_ ? &document_->document : nullptr;
}

AnimationPlayer* Scene::animation()
{
    return document_ && !document_->document.clips.empty() ? &document_->animation : nullptr;
}

void Scene::replaceDocument(RigDocument document)
{
    auto candidate = std::make_unique<DocumentResources>(std::move(document));
    for (std::size_t index = 0; index < candidate->buffers.size(); ++index)
    {
        auto& buffers = candidate->buffers[index];
        const auto& mesh = candidate->document.meshes[index];
        const auto vertices = restVertices(candidate->document, mesh);
        glGenBuffers(1, &buffers.vertices);
        glGenBuffers(1, &buffers.indices);
        glBindBuffer(GL_ARRAY_BUFFER, buffers.vertices);
        glBufferData(GL_ARRAY_BUFFER, vertices.size() * sizeof(Vertex), vertices.data(), GL_STATIC_DRAW);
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
    document_ = std::move(candidate);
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
    if (viewProjectionLocation_ < 0 || surfaceColorLocation_ < 0)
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
    const float aspectRatio = static_cast<float>(pixelWidth) / static_cast<float>(pixelHeight);
    const glm::mat4 projection = glm::perspective(glm::radians(45.0f), aspectRatio, 0.1f, 50.0f);
    const glm::mat4 viewProjection = projection * view;

    glViewport(0, 0, pixelWidth, pixelHeight);
    glEnable(GL_DEPTH_TEST);
    glClearColor(0.10f, 0.12f, 0.15f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    glUseProgram(program_);
    glUniformMatrix4fv(viewProjectionLocation_, 1, GL_FALSE, glm::value_ptr(viewProjection));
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
}
