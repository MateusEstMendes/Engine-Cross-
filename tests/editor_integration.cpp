#include "editor.hpp"
#include "scene.hpp"

#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>
#include <glm/common.hpp>
#include <glm/ext/matrix_transform.hpp>
#include <imgui_internal.h>
#include <ImGuizmo.h>

#include <algorithm>
#include <cmath>
#include <iostream>
#include <stdexcept>
#include <type_traits>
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

struct SdlQuit
{
    ~SdlQuit() { SDL_Quit(); }
};

using Window = std::unique_ptr<SDL_Window, decltype(&SDL_DestroyWindow)>;
using Context = std::unique_ptr<std::remove_pointer_t<SDL_GLContext>, decltype(&SDL_GL_DestroyContext)>;

std::vector<std::uint8_t> render(const Scene& scene, const glm::mat4& view)
{
    constexpr int width = 600;
    constexpr int height = 360;
    scene.draw(view, width, height);
    std::vector<std::uint8_t> pixels(width * height * 4);
    glReadPixels(0, 0, width, height, GL_RGBA, GL_UNSIGNED_BYTE, pixels.data());
    require(glGetError() == GL_NO_ERROR, "OpenGL readback failed");
    return pixels;
}

std::size_t changedChannels(const std::vector<std::uint8_t>& before, const std::vector<std::uint8_t>& after)
{
    std::size_t count = 0;
    for (std::size_t index = 0; index < before.size(); ++index)
    {
        count += std::abs(static_cast<int>(before[index]) - after[index]) > 8;
    }
    return count;
}

void drop(Editor& editor, SDL_Window* window, const char* path)
{
    SDL_Event event{};
    event.type = SDL_EVENT_DROP_FILE;
    event.drop.windowID = SDL_GetWindowID(window);
    event.drop.data = path;
    editor.processEvent(event);
}

EditorFrame drawFrame(Editor& editor, SDL_Window* window, Scene& scene, float framebufferScale = 0.0f)
{
    int width = 0;
    int height = 0;
    require(SDL_GetWindowSizeInPixels(window, &width, &height), "Unavailable editor dimensions");
    editor.beginFrame();
    if (framebufferScale > 0.0f)
    {
        ImGui::GetIO().DisplayFramebufferScale = {framebufferScale, framebufferScale};
    }
    return editor.draw(scene, width, height, 0.0f);
}

EditorFrame click(Editor& editor, SDL_Window* window, Scene& scene, const ImVec2& cursor)
{
    auto& io = ImGui::GetIO();
    io.AddMousePosEvent(cursor.x, cursor.y);
    drawFrame(editor, window, scene);
    io.AddMouseButtonEvent(ImGuiMouseButton_Left, true);
    drawFrame(editor, window, scene);
    io.AddMouseButtonEvent(ImGuiMouseButton_Left, false);
    return drawFrame(editor, window, scene);
}

ImVec2 bonePosition(const Scene& scene, const ImGuiWindow& viewport, const EditorFrame& frame, SkeletonNodeId id)
{
    const auto& wires = scene.boneWires();
    const auto wire = std::find_if(wires.begin(), wires.end(), [id](const BoneWire& value) { return value.id == id; });
    require(wire != wires.end(), "Expected bone wire missing");
    const auto projection = sceneViewProjection(FlyCamera{}.viewMatrix(), frame.viewportWidth, frame.viewportHeight);
    const auto clip = projection * glm::vec4(glm::mix(wire->points[0], wire->points[1], 0.5f), 1.0f);
    const auto& scale = ImGui::GetIO().DisplayFramebufferScale;
    return {viewport.DC.CursorStartPos.x + (clip.x / clip.w * 0.5f + 0.5f) * frame.viewportWidth / scale.x,
        viewport.DC.CursorStartPos.y + (0.5f - clip.y / clip.w * 0.5f) * frame.viewportHeight / scale.y};
}

void pressKey(Editor& editor, SDL_Window* window, Scene& scene, ImGuiKey key, bool control = false)
{
    auto& io = ImGui::GetIO();
    if (control)
    {
        io.AddKeyEvent(ImGuiMod_Ctrl, true);
    }
    io.AddKeyEvent(key, true);
    drawFrame(editor, window, scene);
    io.AddKeyEvent(key, false);
    if (control)
    {
        io.AddKeyEvent(ImGuiMod_Ctrl, false);
    }
    drawFrame(editor, window, scene);
}

void checkPoseDrag(Editor& editor, SDL_Window* window, Scene& scene)
{
    auto* player = scene.animation();
    const auto bone = scene.document()->skins.front().back().node;
    const auto& skeleton = scene.document()->skeleton;
    const auto before = skeleton.poseLocal(bone);
    const auto rest = skeleton.restGlobal(bone);
    const float time = player->time();
    scene.selectBone(bone);
    scene.setPoseMode(true);
    auto* history = scene.poseHistory();
    require(history && !player->playing() && player->time() == time && skeleton.poseLocal(bone) == before,
        "Pose Mode did not keep the displayed clip sample");
    drawFrame(editor, window, scene);
    auto* panel = ImGui::FindWindowByName("Pose");
    require(panel != nullptr, "Pose panel was not created");
    ImGui::DockContextProcessUndockWindow(ImGui::GetCurrentContext(), panel);
    ImGui::SetWindowPos(panel, {24.0f, 52.0f});
    ImGui::SetWindowSize(panel, {320.0f, 210.0f});
    drawFrame(editor, window, scene);
    const auto origin = panel->DC.CursorStartPos;
    const float x = origin.x + 30.0f;
    const float y = origin.y + ImGui::GetFrameHeightWithSpacing() + ImGui::GetTextLineHeightWithSpacing()
        + ImGui::GetFrameHeight() * 0.5f;
    auto& io = ImGui::GetIO();
    io.AddMousePosEvent(x, y);
    drawFrame(editor, window, scene);
    io.AddMouseButtonEvent(ImGuiMouseButton_Left, true);
    drawFrame(editor, window, scene);
    require(history->active() && !history->canUndo(), "Mouse down did not start one pose gesture");
    io.AddMousePosEvent(x + 30.0f, y);
    drawFrame(editor, window, scene);
    const auto beforePreview = render(scene, FlyCamera{}.viewMatrix());
    io.AddMousePosEvent(x + 65.0f, y);
    const auto previewFrame = drawFrame(editor, window, scene);
    const auto afterPreview = render(scene, FlyCamera{}.viewMatrix());
    const auto after = skeleton.poseLocal(bone);
    require(after != before && previewFrame.skinningMs > 0.0 && changedChannels(beforePreview, afterPreview) > 100,
        "A pose preview did not update the GLB geometry in the same frame");
    require(!history->canUndo() && skeleton.restGlobal(bone) == rest, "Preview changed history or rest pose");
    io.AddMouseButtonEvent(ImGuiMouseButton_Left, false);
    drawFrame(editor, window, scene);
    require(history->canUndo() && !history->active(), "Release did not commit the pose gesture");
    pressKey(editor, window, scene, ImGuiKey_Z, true);
    require(skeleton.poseLocal(bone) == before && !history->canUndo(), "Ctrl+Z did not undo the whole drag");
    pressKey(editor, window, scene, ImGuiKey_Y, true);
    require(skeleton.poseLocal(bone) == after, "Ctrl+Y did not redo the drag");

    io.AddMousePosEvent(x, y);
    drawFrame(editor, window, scene);
    io.AddMouseButtonEvent(ImGuiMouseButton_Left, true);
    drawFrame(editor, window, scene);
    io.AddMousePosEvent(x + 40.0f, y);
    drawFrame(editor, window, scene);
    require(skeleton.poseLocal(bone) != after, "Second drag did not preview a change");
    pressKey(editor, window, scene, ImGuiKey_Escape);
    io.AddMouseButtonEvent(ImGuiMouseButton_Left, false);
    drawFrame(editor, window, scene);
    require(skeleton.poseLocal(bone) == after && !history->active(), "Escape did not restore the pose");
    pressKey(editor, window, scene, ImGuiKey_Z, true);
    require(skeleton.poseLocal(bone) == before && !history->canUndo(), "Cancelled drag entered the history");
    pressKey(editor, window, scene, ImGuiKey_Y, true);
    scene.setPoseMode(false);
}

ImVec2 projectGizmoPoint(const ImGuiWindow& viewport, const EditorFrame& frame, const glm::vec4& point)
{
    const auto clip = sceneViewProjection(FlyCamera{}.viewMatrix(), frame.viewportWidth, frame.viewportHeight) * point;
    const auto scale = ImGui::GetIO().DisplayFramebufferScale;
    return {viewport.DC.CursorStartPos.x + (clip.x / clip.w * 0.5f + 0.5f) * frame.viewportWidth / scale.x,
        viewport.DC.CursorStartPos.y + (0.5f - clip.y / clip.w * 0.5f) * frame.viewportHeight / scale.y};
}

void dragGizmo(Editor& editor, SDL_Window* window, Scene& scene, ImVec2 start, ImVec2 end,
    float framebufferScale, const char* handle)
{
    auto& io = ImGui::GetIO();
    const auto bone = scene.selectedBone();
    io.AddMousePosEvent(start.x, start.y);
    drawFrame(editor, window, scene, framebufferScale);
    require(ImGuizmo::IsOver(), handle);
    io.AddMouseButtonEvent(ImGuiMouseButton_Left, true);
    drawFrame(editor, window, scene, framebufferScale);
    require(scene.poseHistory()->active() && scene.selectedBone() == bone,
        "Gizmo activation lost priority over viewport selection");
    io.AddMousePosEvent(end.x, end.y);
    drawFrame(editor, window, scene, framebufferScale);
    io.AddMouseButtonEvent(ImGuiMouseButton_Left, false);
    drawFrame(editor, window, scene, framebufferScale);
    require(!scene.poseHistory()->active() && scene.poseHistory()->canUndo(), "Gizmo did not commit on release");
}

void checkFkGizmos(Editor& editor, SDL_Window* window, Scene& scene, ImGuiWindow& viewport)
{
    auto* panel = ImGui::FindWindowByName("Pose");
    require(panel != nullptr, "Missing FK controls");
    ImGui::SetWindowPos(panel, {570.0f, 75.0f});
    ImGui::SetWindowSize(panel, {320.0f, 310.0f});
    auto& io = ImGui::GetIO();
    auto* history = scene.poseHistory();
    const auto& skeleton = scene.document()->skeleton;
    const auto before = skeleton.poseLocal(2);
    const auto world = skeleton.poseGlobal(2);
    const auto worldOrigin = world[3];
    pressKey(editor, window, scene, ImGuiKey_W);
    const auto unscaledFrame = drawFrame(editor, window, scene);
    const float logicalWidth = unscaledFrame.viewportWidth / io.DisplayFramebufferScale.x;
    const auto panelOrigin = panel->DC.CursorStartPos;
    const float modeRow = panelOrigin.y + 8.0f * ImGui::GetFrameHeightWithSpacing() +
        ImGui::GetTextLineHeightWithSpacing() + 0.5f * ImGui::GetFrameHeight();
    constexpr float scale = 1.5f;
    auto frame = drawFrame(editor, window, scene, scale);
    require(!frame.docked && std::abs(frame.viewportWidth - logicalWidth * scale) <= 1.0f,
        "The floating viewport ignored framebuffer scale");
    auto center = projectGizmoPoint(viewport, frame, worldOrigin);
    const auto windowPosition = viewport.Pos;
    glm::vec4 axis = world[0];
    auto axisPoint = projectGizmoPoint(viewport, frame, worldOrigin + axis);
    auto screenAxis = glm::normalize(glm::vec2(axisPoint.x - center.x, axisPoint.y - center.y));
    // O ImGuizmo escolhe o lado mais próximo da câmera para desenhar cada eixo.
    if (glm::dot(glm::vec3(axis), glm::vec3(4, 3, 5) - glm::vec3(worldOrigin)) < 0)
    {
        screenAxis = -screenAxis;
    }
    dragGizmo(editor, window, scene, {center.x + 19 * screenAxis.x, center.y + 19 * screenAxis.y},
        {center.x + 48 * screenAxis.x, center.y + 48 * screenAxis.y}, scale, "Local W handle not found");
    require(viewport.Pos.x == windowPosition.x && viewport.Pos.y == windowPosition.y,
        "Dragging a gizmo moved the floating viewport");
    glm::vec3 delta = glm::vec3(skeleton.poseGlobal(2)[3] - worldOrigin);
    require(glm::length(delta) > 0.05f && glm::length(glm::cross(glm::normalize(delta),
        glm::normalize(glm::vec3(axis)))) < 0.08f, "Local W did not follow the rotated bone axis");
    require(history->undo() && skeleton.poseLocal(2) == before && !history->canUndo(),
        "Undo did not restore the single FK move");

    click(editor, window, scene, {panelOrigin.x + 81.0f, modeRow});
    frame = drawFrame(editor, window, scene);
    center = projectGizmoPoint(viewport, frame, worldOrigin);
    axisPoint = projectGizmoPoint(viewport, frame, worldOrigin + glm::vec4(1, 0, 0, 0));
    screenAxis = glm::normalize(glm::vec2(axisPoint.x - center.x, axisPoint.y - center.y));
    dragGizmo(editor, window, scene, {center.x + 19 * screenAxis.x, center.y + 19 * screenAxis.y},
        {center.x + 48 * screenAxis.x, center.y + 48 * screenAxis.y}, 0.0f, "Global W handle not found");
    delta = glm::vec3(skeleton.poseGlobal(2)[3] - worldOrigin);
    require(std::abs(delta.x) > 0.05f && std::abs(delta.y) < 0.001f && std::abs(delta.z) < 0.001f,
        "Global W did not follow world X with a rotated parent");
    require(history->undo() && skeleton.poseLocal(2) == before, "Global move changed the reference pose");

    pressKey(editor, window, scene, ImGuiKey_R);
    dragGizmo(editor, window, scene, center, {center.x + 30.0f, center.y}, 0.0f, "Uniform R handle not found");
    const auto scaled = skeleton.poseLocal(2);
    for (int index = 0; index < 3; ++index)
    {
        require(glm::length(glm::vec3(scaled[index] - before[index] * 1.3f)) < 0.015f,
            "Global scale did not apply the same factor to all local axes");
    }
    require(scaled[3] == before[3] && history->undo(), "Scaling moved the joint or failed to undo");

    click(editor, window, scene, {panelOrigin.x + 24.0f, modeRow});
    axisPoint = projectGizmoPoint(viewport, frame, worldOrigin + axis);
    screenAxis = glm::normalize(glm::vec2(axisPoint.x - center.x, axisPoint.y - center.y));
    if (glm::dot(glm::vec3(axis), glm::vec3(4, 3, 5) - glm::vec3(worldOrigin)) < 0)
    {
        screenAxis = -screenAxis;
    }
    dragGizmo(editor, window, scene, {center.x + 19 * screenAxis.x, center.y + 19 * screenAxis.y},
        {center.x + 41 * screenAxis.x, center.y + 41 * screenAxis.y}, 0.0f, "Local R handle not found");
    const auto localScaled = skeleton.poseLocal(2);
    require(glm::length(glm::vec3(localScaled[0] - before[0])) > 0.05f &&
        glm::length(glm::vec3(localScaled[1] - before[1])) < 0.001f &&
        glm::length(glm::vec3(localScaled[2] - before[2])) < 0.001f && localScaled[3] == before[3],
        "Local scale did not isolate the bone X axis");
    require(history->undo() && skeleton.poseLocal(2) == before, "Local scaling failed to undo");

    click(editor, window, scene, {panelOrigin.x + 81.0f, modeRow});
    pressKey(editor, window, scene, ImGuiKey_E);
    std::optional<ImVec2> rotationHandle;
    for (float offset = 12.0f; offset <= 48.0f && !rotationHandle; offset += 2.0f)
    {
        io.AddMousePosEvent(center.x + offset, center.y);
        drawFrame(editor, window, scene);
        if (ImGuizmo::IsOver())
        {
            rotationHandle = ImVec2(center.x + offset, center.y);
        }
    }
    require(rotationHandle.has_value(), "E did not activate the rotation gizmo");
    dragGizmo(editor, window, scene, *rotationHandle, {center.x + 20.0f, center.y - 30.0f}, 0.0f,
        "Global E handle not found");
    require(skeleton.poseLocal(2) != before && skeleton.poseLocal(2)[3] == before[3] && history->undo(),
        "Rotation did not change the bone basis about its joint");

    pressKey(editor, window, scene, ImGuiKey_W);
    io.AddMousePosEvent(center.x, center.y);
    drawFrame(editor, window, scene);
    SDL_Event rightButton{};
    rightButton.type = SDL_EVENT_MOUSE_BUTTON_DOWN;
    rightButton.button.windowID = SDL_GetWindowID(window);
    rightButton.button.button = SDL_BUTTON_RIGHT;
    editor.processEvent(rightButton);
    io.AddMouseButtonEvent(ImGuiMouseButton_Left, true);
    drawFrame(editor, window, scene);
    require(!history->active() && scene.selectedBone() == 2, "Right mouse button did not reserve input for the camera");
    rightButton.type = SDL_EVENT_MOUSE_BUTTON_UP;
    editor.processEvent(rightButton);
    io.AddMouseButtonEvent(ImGuiMouseButton_Left, false);
    drawFrame(editor, window, scene);

    pressKey(editor, window, scene, ImGuiKey_Q);
    click(editor, window, scene, bonePosition(scene, viewport, frame, 1));
    require(scene.selectedBone() == 1 && !history->active(), "Q did not return to bone selection");
}

void checkEditor(Editor& editor, SDL_Window* window, Scene& scene, const char* path, const char* invalid)
{
    drop(editor, window, path);
    drawFrame(editor, window, scene);
    auto frame = drawFrame(editor, window, scene);
    require(frame.docked && frame.viewportWidth > 0, "GLB viewport was not visible and docked");
    require(scene.animation() && scene.document()->meshes.size() == 1, "SDL drop did not open the GLB");

    scene.animation()->seek(0.0f);
    scene.updateGeometry();
    const auto poseStart = render(scene, FlyCamera{}.viewMatrix());
    scene.animation()->play();
    scene.animation()->update(1.0f);
    scene.updateGeometry();
    const auto poseBent = render(scene, FlyCamera{}.viewMatrix());
    require(changedChannels(poseStart, poseBent) > 100, "Animated GLB did not deform in the framebuffer");
    checkPoseDrag(editor, window, scene);

    GLint importedBuffer = 0;
    glGetVertexAttribiv(0, GL_VERTEX_ATTRIB_ARRAY_BUFFER_BINDING, &importedBuffer);
    require(glIsBuffer(importedBuffer) == GL_TRUE, "Missing imported vertex buffer");
    const auto initialRevision = scene.documentRevision();
    drop(editor, window, invalid);
    drawFrame(editor, window, scene);
    require(scene.documentRevision() == initialRevision && scene.animation() && glIsBuffer(importedBuffer) == GL_TRUE,
        "An incompatible drop replaced the document or released its buffer");

    std::string diagnostic;
    require(scene.setNativeRig(armWithSword(), std::nullopt, diagnostic), "Native preset failed");
    require(glIsBuffer(importedBuffer) == GL_FALSE, "Old GLB vertex buffer was not released");
    // Fecha o diagnóstico antes de testar a seleção no novo documento.
    ImGui::ClosePopupToLevel(0, true);
    frame = drawFrame(editor, window, scene);
    auto* hierarchy = ImGui::FindWindowByName("Hierarquia");
    auto* viewport = ImGui::FindWindowByName("Viewport");
    require(hierarchy && viewport && frame.docked, "Editor panels were not created for the rig");
    const auto row = hierarchy->DC.CursorStartPos;
    const float firstBoneY = row.y + ImGui::GetTextLineHeightWithSpacing() + ImGui::GetTextLineHeight() * 0.5f;
    frame = click(editor, window, scene, {row.x + 30.0f, firstBoneY});
    require(scene.selectedBone() == 0, "Hierarchy did not select the root");
    frame = click(editor, window, scene, bonePosition(scene, *viewport, frame, 1));
    require(scene.selectedBone() == 1, "Viewport did not select the forearm");

    ImGui::DockContextProcessUndockWindow(ImGui::GetCurrentContext(), viewport);
    ImGui::SetWindowPos(viewport, {24.0f, 52.0f});
    ImGui::SetWindowSize(viewport, {440.0f, 330.0f});
    frame = drawFrame(editor, window, scene);
    const int floatingWidth = frame.viewportWidth;
    require(!frame.docked && floatingWidth > 0, "Viewport did not float");
    ImGui::SetWindowSize(viewport, {520.0f, 370.0f});
    frame = drawFrame(editor, window, scene);
    require(!frame.docked && frame.viewportWidth != floatingWidth, "Floating viewport did not resize");
    click(editor, window, scene, bonePosition(scene, *viewport, frame, 2));
    require(scene.selectedBone() == 2, "Resized floating viewport did not select the hand");

    require(!scene.poseHistory(), "New document started in Pose Mode");
    scene.setPoseMode(true);
    auto* history = scene.poseHistory();
    require(history && !history->canUndo() && !history->canRedo(), "Pose history crossed documents");
    const auto& skeleton = scene.document()->skeleton;
    const auto attachment = scene.document()->meshes.back().node;
    const auto swordBefore = skeleton.poseGlobal(attachment);
    const auto wiresBefore = scene.boneWires();
    auto hand = skeleton.poseLocal(2);
    hand[3].y += 0.5f;
    require(history->begin() && history->preview(2, hand), "Native hand pose preview failed");
    drawFrame(editor, window, scene);
    require(skeleton.poseGlobal(attachment) != swordBefore && scene.boneWires().back().points != wiresBefore.back().points,
        "Native sword or bone overlay did not follow the hand");
    history->cancel();
    require(skeleton.poseGlobal(attachment) == swordBefore, "Native attachment did not return on cancel");
    checkFkGizmos(editor, window, scene, *viewport);
}

void checkOverlay(Scene& scene)
{
    NativeRig rig;
    const auto start = rig.addBone(std::nullopt);
    const auto end = rig.addBone(start);
    rig.bone(start).local.translation = {-0.5f, 0.0f, 0.0f};
    rig.bone(end).local.translation = {1.0f, 0.0f, 0.0f};
    rig.attachments.push_back({start, AttachmentShape::Block, {0.5f, 0.0f, 1.0f}, {2.0f, 1.0f, 0.3f}});
    std::string diagnostic;
    require(scene.setNativeRig(std::move(rig), end, diagnostic), "Overlay test rig failed");
    const auto view = glm::lookAt(glm::vec3(0, 0, 5), glm::vec3(0), glm::vec3(0, 1, 0));
    const auto covered = render(scene, view);
    scene.updateBoneWires();
    const auto overlay = render(scene, view);
    require(changedChannels(covered, overlay) > 100, "Bone overlay failed behind the mesh");
    const auto projection = sceneViewProjection(view, 600, 360);
    require(pickBone(scene.boneWires(), projection, {300, 180}, {600, 360}, 8) == end,
        "The covered bone could not be picked");
}
}

int main(int argc, char** argv)
{
    if (argc != 3)
    {
        return 1;
    }
    try
    {
        const SdlQuit sdl;
        require(SDL_Init(SDL_INIT_VIDEO), SDL_GetError());
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 2);
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 1);
        SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 16);
        const Window window(SDL_CreateWindow("EngineCross Editor Integration", 960, 540,
            SDL_WINDOW_OPENGL | SDL_WINDOW_HIDDEN | SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY), SDL_DestroyWindow);
        require(window != nullptr, SDL_GetError());
        const Context context(SDL_GL_CreateContext(window.get()), SDL_GL_DestroyContext);
        require(context != nullptr, SDL_GetError());
        require(gladLoadGL(SDL_GL_GetProcAddress) != 0 && GLAD_GL_VERSION_2_1, "Missing OpenGL 2.1");
        Scene scene;
        Editor editor;
        require(scene.initialize() && editor.initialize(window.get(), context.get()), "Failed to start the editor");
        checkEditor(editor, window.get(), scene, argv[1], argv[2]);
        checkOverlay(scene);
    }
    catch (const std::exception& error)
    {
        std::cerr << error.what() << '\n';
        return 1;
    }
    return 0;
}
