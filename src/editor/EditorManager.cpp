//
//  EditorManager.cpp
//  Cucumber
//
//  Created by Fedor Artemenkov on 08.08.26.
//

#include "EditorManager.h"

#include "renderer/RenderDevice.h"
#include "TextureLibrary.h"

#include "ViewportPanel.h"
#include "EditorCamera.h"
#include "InspectorPanel.h"
#include "AssetsPanel.h"
#include "HierarchyPanel.h"
#include "TextureBrowserPanel.h"

#include "scene/SceneManager.h"
#include "scene/SceneSerializer.h"
#include "scene/World.h"
#include "scene/Entity.h"
#include "scripting/ScriptEngine.h"
#include "core/ProjectManager.h"

#include "EntityFactory.h"

#include "editing/LevelEditOverlay.h"
#include "LevelEditController.h"

#define IMGUI_DEFINE_MATH_OPERATORS
#include <imgui.h>

#include <imgui_impl_glfw.h>
#include <imgui_impl_opengl3.h>

#include "../vendor/tinyfiledialogs.h"
#include "../vendor/IconsMaterialDesignIcons.h"

#include "../vendor/stb_image.h"

#include <glad/glad.h>

#include <cstdlib>
#include <cstring>
#include <memory>
#include <filesystem>
#include <algorithm>
#include <cmath>
#include <fstream>
#include <iostream>

#include "../vendor/json.hpp"

struct EditorPrefabEditState
{
    nlohmann::json sceneSnapshot;
    std::string scenePath;
    EditorCamera camera;
    bool isTemporaryPackage = false;
};

static void DrawScriptConsoleWindow();

static ImTextureID LoadTextureFromFile(const char* filename);
static ImTextureID s_projectIcon = 0;

namespace
{
    bool ReadCameraVector(const nlohmann::json& value, glm::vec3& result)
    {
        if (!value.is_array() || value.size() != 3 ||
            !value[0].is_number() || !value[1].is_number() || !value[2].is_number()) return false;

        result = { value[0].get<float>(), value[1].get<float>(), value[2].get<float>() };
        return std::isfinite(result.x) && std::isfinite(result.y) && std::isfinite(result.z);
    }

    nlohmann::json SaveCamera(const EditorCamera& camera)
    {
        return {
            {"position", {camera.position.x, camera.position.y, camera.position.z}},
            {"yaw", camera.yaw},
            {"pitch", camera.pitch},
            {"mode", static_cast<int>(camera.mode())},
            {"ortho_center", {camera.orthoCenter.x, camera.orthoCenter.y, camera.orthoCenter.z}},
            {"ortho_half_height", camera.orthoHalfHeight}
        };
    }

    bool LoadCamera(const nlohmann::json& data, EditorCamera& camera)
    {
        if (!data.is_object() ||
            !data.contains("position") || !data.contains("yaw") || !data.contains("pitch") ||
            !data.contains("mode") || !data.contains("ortho_center") ||
            !data.contains("ortho_half_height")) return false;

        glm::vec3 position;
        glm::vec3 orthoCenter;
        const auto& mode = data["mode"];
        const auto& halfHeight = data["ortho_half_height"];
        const auto& yaw = data["yaw"];
        const auto& pitch = data["pitch"];
        if (!ReadCameraVector(data["position"], position) ||
            !ReadCameraVector(data["ortho_center"], orthoCenter) ||
            !mode.is_number_integer() || mode.get<int>() < 0 || mode.get<int>() > 3 ||
            !halfHeight.is_number() || !std::isfinite(halfHeight.get<float>()) ||
            halfHeight.get<float>() < 8.0f || halfHeight.get<float>() > 32768.0f ||
            !yaw.is_number() || !std::isfinite(yaw.get<float>()) ||
            !pitch.is_number() || !std::isfinite(pitch.get<float>())) return false;

        camera.position = position;
        camera.yaw = yaw.get<float>();
        camera.pitch = pitch.get<float>();
        camera.setMode(static_cast<EditorViewMode>(mode.get<int>()));
        camera.orthoCenter = orthoCenter;
        camera.orthoHalfHeight = halfHeight.get<float>();
        return true;
    }
}

EditorManager::EditorManager()
{
    const char* home = std::getenv("HOME");
    const std::string defaultLocation = home
    ? (std::filesystem::path(home) / "Cucumber Projects").string()
    : std::filesystem::current_path().string();
    std::snprintf(m_projectLocationBuffer, sizeof(m_projectLocationBuffer), "%s", defaultLocation.c_str());
    
    m_pViewportPanel = new ViewportPanel(ICON_MDI_CAMERA " Viewport", 0);
    m_viewportPanels.push_back(m_pViewportPanel);
    m_pViewportPanel->m_manager = this;
    m_panels.push_back(m_pViewportPanel);
    
//    auto m_pViewportPanel2 = new ViewportPanel(ICON_MDI_CAMERA " Viewport2", 1);
//    m_viewportPanels.push_back(m_pViewportPanel2);
//    m_pViewportPanel2->m_manager = this;
//    m_panels.push_back(m_pViewportPanel2);
    
    m_pHierarchyPanel = new HierarchyPanel();
    m_pHierarchyPanel->m_manager = this;
    m_panels.push_back(m_pHierarchyPanel);
    
    m_pInspectorPanel = new InspectorPanel();
    m_pInspectorPanel->m_manager = this;
    m_panels.push_back(m_pInspectorPanel);
    
    m_pAssetsPanel = new AssetsPanel();
    m_pAssetsPanel->m_manager = this;
    m_panels.push_back(m_pAssetsPanel);
    
    m_pTextureBrowserPanel = new TextureBrowserPanel("Textures");
    m_pTextureBrowserPanel->m_manager = this;
    m_panels.push_back(m_pTextureBrowserPanel);

    m_levelEditController = std::make_unique<LevelEditController>();
    
    g_EditorManager = this;
    
    s_projectIcon = LoadTextureFromFile("resources/icons/project.png");
}

EditorManager::~EditorManager()
{
    m_levelEditController->end();
    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplGlfw_Shutdown();
}

LevelEditController& EditorManager::levelEditController()
{
    return *m_levelEditController;
}

void EditorManager::createNewScene(const std::string& name)
{
    requestTransition(PendingTransition::NewScene, {}, name);
}

bool EditorManager::openScene(const std::string& filePath)
{
    if (ProjectManager::Get().hasOpenProject() || SceneManager::Get().getActiveScene())
    {
        requestTransition(PendingTransition::OpenScene, filePath);
        return true;
    }
    return openSceneNow(filePath);
}

bool EditorManager::openSceneNow(const std::string& filePath)
{
    auto scene = SceneManager::Get().loadSceneFile(filePath);
    if (!scene) return false;

    m_levelEditController->end();
    setEntity(nullptr);
    SceneManager::Get().replaceActiveScene(std::move(scene));
    if (!SceneManager::Get().getActiveScene()->isPrefabContext()) loadEditorCameraState(filePath);
    m_prefabEdit.reset();
    return true;
}

bool EditorManager::createNewSceneNow(const std::string& name, std::string& error)
{
    m_levelEditController->end();
    setEntity(nullptr);
    if (!SceneManager::Get().createNewScene(name, error)) return false;
    resetEditorCamera();
    m_prefabEdit.reset();
    saveEditorCameraState(SceneManager::Get().getActiveScene()->m_filePath);
    return true;
}

bool EditorManager::saveCurrentScene()
{
    WorldScene* scene = SceneManager::Get().getActiveScene();
    if (!scene) return false;

    bool savedByLevelEditController = false;
    if (Level* level = scene->getLevel(); level && m_levelEditController->isEditing(level))
    {
        if (!m_levelEditController->save(level)) return false;
        savedByLevelEditController = true;
    }

    if (scene->m_isTemporaryPackage)
    {
        char const* filter[1] = { "*.scene" };
        const auto scenesPath = ProjectManager::Get().scenesPath();
        const auto initialPath = scenesPath / (scene->m_name + ".scene");
        const char* path = tinyfd_saveFileDialog("Save Scene Package", initialPath.string().c_str(),
                                                  1, filter, nullptr);
        if (!path) return false;
        return saveCurrentSceneAs(path);
    }

    if (!savedByLevelEditController && !SceneManager::Get().saveCurrent()) return false;
    if (const auto* scene = SceneManager::Get().getActiveScene(); scene && !scene->isPrefabContext())
        saveEditorCameraState(scene->m_filePath);
    return true;
}

bool EditorManager::saveCurrentSceneForTransition()
{
    WorldScene* scene = SceneManager::Get().getActiveScene();
    if (!scene || !scene->isPrefabContext() || !m_prefabEdit)
        return saveCurrentScene();

    if (!saveCurrentScene()) return false;

    const bool wasEditingLevel =
        scene->getLevel() && m_levelEditController->isEditing(scene->getLevel());
    const EditorCamera prefabCamera = editorCamera();
    m_levelEditController->end();
    auto prefabScene = SceneManager::Get().takeActiveScene();

    auto restoredScene = std::make_unique<WorldScene>();
    if (!SceneSerializer::LoadSceneFromMemory(restoredScene.get(), m_prefabEdit->sceneSnapshot))
    {
        SceneManager::Get().replaceActiveScene(std::move(prefabScene));
        if (wasEditingLevel) m_levelEditController->begin(SceneManager::Get().getActiveScene()->getLevel());
        editorCamera() = prefabCamera;
        return false;
    }
    restoredScene->m_filePath = m_prefabEdit->scenePath;
    restoredScene->m_isTemporaryPackage = m_prefabEdit->isTemporaryPackage;
    SceneManager::Get().replaceActiveScene(std::move(restoredScene));
    editorCamera() = m_prefabEdit->camera;

    if (!saveCurrentScene())
    {
        SceneManager::Get().replaceActiveScene(std::move(prefabScene));
        if (wasEditingLevel) m_levelEditController->begin(SceneManager::Get().getActiveScene()->getLevel());
        editorCamera() = prefabCamera;
        return false;
    }

    m_prefabEdit.reset();
    return true;
}

bool EditorManager::saveCurrentSceneAs(const std::string& filePath)
{
    if (!SceneManager::Get().getActiveScene()) return false;
    if (SceneManager::Get().saveCurrentAs(filePath))
    {
        if (const auto* scene = SceneManager::Get().getActiveScene(); scene && !scene->isPrefabContext())
            saveEditorCameraState(scene->m_filePath);
        return true;
    }
    return false;
}

bool EditorManager::enterPrefabEditMode(const std::string& prefabPath)
{
    WorldScene* activeScene = SceneManager::Get().getActiveScene();
    if (!activeScene || activeScene->isPrefabContext() || activeScene->isSimulationMode()) return false;

    m_levelEditController->end();
    auto editState = std::make_unique<EditorPrefabEditState>();
    editState->scenePath = activeScene->m_filePath;
    editState->camera = editorCamera();
    editState->isTemporaryPackage = activeScene->m_isTemporaryPackage;
    if (!SceneSerializer::SaveSceneToMemory(activeScene, editState->sceneSnapshot)) return false;

    auto prefabScene = SceneManager::Get().loadSceneFile(prefabPath);
    if (!prefabScene) return false;

    setEntity(nullptr);
    SceneManager::Get().replaceActiveScene(std::move(prefabScene));
    m_prefabEdit = std::move(editState);
    loadEditorCameraState(prefabPath);
    return true;
}

void EditorManager::exitPrefabEditMode()
{
    WorldScene* activeScene = SceneManager::Get().getActiveScene();
    if (!m_prefabEdit || !activeScene || !activeScene->isPrefabContext()) return;

    m_levelEditController->end();
    auto restoredScene = std::make_unique<WorldScene>();
    if (!SceneSerializer::LoadSceneFromMemory(restoredScene.get(), m_prefabEdit->sceneSnapshot)) return;
    restoredScene->m_filePath = m_prefabEdit->scenePath;

    setEntity(nullptr);
    SceneManager::Get().replaceActiveScene(std::move(restoredScene));
    editorCamera() = m_prefabEdit->camera;
    m_prefabEdit.reset();
}

void EditorManager::startSimulation()
{
    m_levelEditController->end();
    SceneManager::Get().startSimulation();
}

void EditorManager::stopSimulation()
{
    setEntity(nullptr);
    SceneManager::Get().stopSimulation();
}

void EditorManager::saveEditorCameraState(const std::filesystem::path& scenePath)
{
    if (scenePath.empty()) return;

    const std::filesystem::path statePath = scenePath / "editor.json";
    std::ofstream file(statePath);
    if (!file.is_open())
    {
        std::cerr << "[EditorManager] Cannot save editor camera state: " << statePath << '\n';
        return;
    }

    file << nlohmann::json{{"camera", SaveCamera(editorCamera())}}.dump(2);
    if (!file) std::cerr << "[EditorManager] Failed to write editor camera state: " << statePath << '\n';
}

void EditorManager::loadEditorCameraState(const std::filesystem::path& scenePath)
{
    editorCamera() = EditorCamera{};
    if (scenePath.empty()) return;

    const std::filesystem::path statePath = scenePath / "editor.json";
    std::filesystem::path sourcePath = statePath;
    if (!std::filesystem::exists(sourcePath)) return;

    std::ifstream file(sourcePath);
    if (!file.is_open())
    {
        std::cerr << "[EditorManager] Cannot read editor camera state: " << sourcePath << '\n';
        return;
    }

    nlohmann::json data;
    try
    {
        file >> data;
    }
    catch (const nlohmann::json::parse_error& error)
    {
        std::cerr << "[EditorManager] Invalid editor camera JSON in " << sourcePath << ": " << error.what() << '\n';
        return;
    }

    const char* key = "camera";
    if (!data.is_object() || !data.contains(key) || !LoadCamera(data[key], editorCamera()))
    {
        std::cerr << "[EditorManager] Invalid editor camera data in " << sourcePath << '\n';
    }
}

void EditorManager::update(float dt)
{
    for (auto panel : m_panels)
    {
        panel->update(dt);
    }
}

void EditorManager::collectViews(WorldScene& scene, std::vector<ViewDesc>& out)
{
    // Общее для всех видов за этот кадр
    EditorViewContext context;
    context.gridStep = gridSize;
    
    auto* map = scene.getLevel();
    
    // Каркас нужен панелям в режиме Wireframe и всем видам, пока идёт правка уровня
    const bool editing = map && m_levelEditController->isEditing(map);
    const bool wantsWireframe = editing || std::any_of(m_viewportPanels.begin(), m_viewportPanels.end(),
                                                       [](ViewportPanel* panel) { return panel->viewport().shadeMode == ShadeMode::Wireframe; });
    if (wantsWireframe) context.wireframeLines = m_levelWireframe.sync(map);
    
    for (auto* panel : m_viewportPanels)
    {
        panel->collectViews(scene, out, context);
    }
    
    // Оверлей правки уровня накапливается один раз за кадр, а виды с ViewFlag::EditOverlay рисуют его при Flush
    // (см. RenderDevice::renderView). Нет таких видов (панели свёрнуты, идёт игра) значит копить нечего.
    const bool overlayWanted = std::any_of(out.begin(), out.end(),
                                           [](const ViewDesc& view) { return (view.flags & ViewFlag::EditOverlay) != 0; });
    if (!overlayWanted) return;
    
    if (auto* map = scene.getLevel())
    {
        if (auto* edit = m_levelEditController->session(map)) DrawLevelEditOverlay(*edit);
    }
}

void EditorManager::startFrame()
{
    ImGui_ImplOpenGL3_NewFrame();
    ImGui_ImplGlfw_NewFrame();
    ImGui::NewFrame();
}

void EditorManager::draw()
{
    glEnable(GL_FRAMEBUFFER_SRGB);
    
    if (m_showProjectLauncher)
    {
        drawProjectLauncher();
    }
    else
    {
        drawMenuBar();
        
        ImGuiViewport* viewport = ImGui::GetMainViewport();
        ImGui::SetNextWindowPos(viewport->Pos);
        ImGui::SetNextWindowSize(viewport->Size);
        ImGui::SetNextWindowViewport(viewport->ID);
        
        ImGuiWindowFlags flags =
        ImGuiWindowFlags_NoDocking | ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoCollapse |
        ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoBringToFrontOnFocus |
        ImGuiWindowFlags_NoNavFocus | ImGuiWindowFlags_MenuBar;
        
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
        ImGui::Begin("DockSpace", nullptr, flags);
        ImGui::PopStyleVar();
        ImGui::DockSpace(ImGui::GetID("MainDockSpace"));
        ImGui::End();
        
        drawPanels();
    }

    drawTransitionDialog();
    
    ImGui::Render();
    ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
}

static void InitFonts(ImGuiIO& io)
{
    // 1. Настраиваем общую конфигурацию для FontAwesome
    ImFontConfig config;
    config.MergeMode = true;        // КРИТИЧЕСКИ ВАЖНО: сливает FA с предыдущим добавленным шрифтом
    config.PixelSnapH = true;       // Четкое выравнивание пикселей для иконок
    config.GlyphMinAdvanceX = 17.0f; // Выравниваем шаг под размер вашего шрифта (17.0f)
    
    static const ImWchar icon_ranges[] = { ICON_MIN_MDI, ICON_MAX_MDI, 0 };
    
    // ----------------------------------------------------
    // СЕКЦИЯ 1: Загрузка Medium шрифта + FontAwesome к нему
    // ----------------------------------------------------
    // Загружаем основной Medium (он автоматически станет Fonts[0])
    io.FontDefault = io.Fonts->AddFontFromFileTTF("resources/fonts/Ruda/Ruda-Medium.ttf", 17.0f);
    
    io.Fonts->AddFontFromFileTTF("resources/fonts/materialdesignicons-webfont.ttf", 14.0f, &config, icon_ranges);
    
    
    // ----------------------------------------------------
    // СЕКЦИЯ 2: Загрузка Bold шрифта + FontAwesome к нему
    // ----------------------------------------------------
    // Загружаем основной Bold (он станет Fonts[1])
    io.Fonts->Fonts[1] = io.Fonts->AddFontFromFileTTF("resources/fonts/Ruda/Ruda-Bold.ttf", 17.0f);
    
    // Сливаем FontAwesome с Bold
    io.Fonts->AddFontFromFileTTF("resources/fonts/materialdesignicons-webfont.ttf", 17.0f, &config, icon_ranges);
    
    
    
    io.Fonts->Fonts[2] = io.Fonts->AddFontFromFileTTF("resources/fonts/Ruda/Ruda-Regular.ttf", 15.0f);
    //    io.Fonts->AddFontFromFileTTF("resources/fonts/materialdesignicons-webfont.ttf", 18.0f, &config, icon_ranges);
}

void EditorManager::init(struct GLFWwindow *window)
{
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
    io.ConfigFlags |= ImGuiConfigFlags_DockingEnable;
    
    ImGui_ImplGlfw_InitForOpenGL(window, true);
    ImGui_ImplOpenGL3_Init("#version 150");
    
    InitFonts(io);
    
    // Rounding
    ImGui::GetStyle().WindowRounding = 0.0;
    ImGui::GetStyle().ChildRounding = 4.0;
    ImGui::GetStyle().FrameRounding = 4.0;
    ImGui::GetStyle().TabRounding = 0.0;
    ImGui::GetStyle().PopupRounding = 4.0;
    ImGui::GetStyle().GrabRounding = 3.0;
    
    ImGui::GetStyle().PopupBorderSize = 1.0;
    
    ImGui::GetStyle().SeparatorTextBorderSize = 1.0f;
    
    // Padding
    ImGui::GetStyle().FramePadding = ImVec2(6, 3);
    
    // Size
    ImGui::GetStyle().GrabMinSize = 11.0;
    
    ImGui::GetStyle().TabBarOverlineSize = 0.0f;
    
    ImGui::GetStyle().DragDropTargetRounding = 0;
    ImGui::GetStyle().DragDropTargetBorderSize = 1;
    
    // Show/Hide
    ImGui::GetStyle().WindowMenuButtonPosition = ImGuiDir::ImGuiDir_None;
    
    ImVec4* colors = ImGui::GetStyle().Colors;
    
    colors[ImGuiCol_WindowBg]            = ImVec4(29.0f/255, 29.0f/255, 37.0f/255, 1.0);
    colors[ImGuiCol_PopupBg]             = ImVec4(0.20, 0.21, 0.21, 1.0);
    colors[ImGuiCol_Text]                = ImVec4(250.0f/255, 250.0f/255, 250.0f/255, 0.6);
    colors[ImGuiCol_ModalWindowDimBg]    = ImVec4(0.0f, 0.0f, 0.0f, 0.6f);

    // Follow Main Theme Color
    colors[ImGuiCol_DockingPreview]      = ImVec4(0.84, 0.65, 0.19, 1.0);
    colors[ImGuiCol_CheckMark]           = ImVec4(0.84, 0.65, 0.19, 1.0);
    colors[ImGuiCol_SliderGrab]          = ImVec4(0.84, 0.65, 0.19, 1.0);
    colors[ImGuiCol_SliderGrabActive]    = ImVec4(0.84, 0.65, 0.19, 1.0);
    colors[ImGuiCol_ResizeGrip]          = ImVec4(0.84, 0.65, 0.19, 1.0);
    
    // Headers
    colors[ImGuiCol_Header]              = ImVec4(0.20, 0.21, 0.21, 1.0);
    colors[ImGuiCol_HeaderHovered]       = ImVec4(0.30, 0.30, 0.30, 1.0);
    colors[ImGuiCol_HeaderActive]        = ImVec4(0.15, 0.15, 0.15, 1.0);
    
    // Buttons
    colors[ImGuiCol_Button]              = ImVec4(0.20, 0.21, 0.21, 1.0);
    colors[ImGuiCol_ButtonHovered]       = ImVec4(0.30, 0.30, 0.30, 1.0);
    colors[ImGuiCol_ButtonActive]        = ImVec4(0.15, 0.15, 0.15, 1.0);
    
    // Frame BG
    colors[ImGuiCol_FrameBg]             = ImVec4(0.20, 0.21, 0.21, 1.0);
    colors[ImGuiCol_FrameBgHovered]      = ImVec4(0.30, 0.30, 0.30, 1.0);
    colors[ImGuiCol_FrameBgActive]       = ImVec4(0.15, 0.15, 0.15, 1.0);
    
    // Tabs
    colors[ImGuiCol_Tab]                 = ImVec4(50.0f/255, 50.0f/255, 58.0f/255, 0.0);
    colors[ImGuiCol_TabHovered]          = ImVec4(29.0f/255, 29.0f/255, 37.0f/255, 1.0);
    colors[ImGuiCol_TabActive]           = ImVec4(29.0f/255, 29.0f/255, 37.0f/255, 1.0);
    colors[ImGuiCol_TabDimmed]           = ImVec4(50.0f/255, 50.0f/255, 58.0f/255, 0.0);
    colors[ImGuiCol_TabDimmedSelected]   = ImVec4(29.0f/255, 29.0f/255, 37.0f/255, 1.0);
    
    // Title
    colors[ImGuiCol_TitleBg]             = ImVec4(50.0f/255, 50.0f/255, 58.0f/255, 1.0);
    colors[ImGuiCol_TitleBgActive]       = ImVec4(50.0f/255, 50.0f/255, 58.0f/255, 1.0);
    colors[ImGuiCol_TitleBgCollapsed]    = ImVec4(50.0f/255, 50.0f/255, 58.0f/255, 1.0);
    
    // Separator
    colors[ImGuiCol_Separator]           = ImVec4(63.0f/255, 68.0f/255, 81.0f/255, 1.0);
    colors[ImGuiCol_SeparatorHovered]    = ImVec4(63.0f/255, 68.0f/255, 81.0f/255, 1.0);
    colors[ImGuiCol_SeparatorActive]     = ImVec4(63.0f/255, 68.0f/255, 81.0f/255, 1.0);
    
    //    // ScrollBar
    colors[ImGuiCol_ScrollbarBg]         = ImVec4(0.15, 0.15, 0.15, 1.0);
}

void EditorManager::showTextureBrowser()
{
    m_pTextureBrowserPanel->isVisible = true;
    m_pTextureBrowserPanel->requestFocus();
}

void EditorManager::requestTransition(PendingTransition transition,
                                      const std::filesystem::path& path,
                                      const std::string& sceneName)
{
    if (m_pendingTransition != PendingTransition::None) return;

    if (WorldScene* scene = SceneManager::Get().getActiveScene(); scene && scene->isSimulationMode())
        stopSimulation();

    const bool projectTransition =
        transition == PendingTransition::CloseProject ||
        transition == PendingTransition::OpenProject ||
        transition == PendingTransition::ExitApplication;
    const bool hasCurrentScene = SceneManager::Get().getActiveScene() != nullptr;
    const bool shouldPrompt = hasCurrentScene ||
        (projectTransition && ProjectManager::Get().hasOpenProject());

    if (shouldPrompt)
    {
        m_pendingTransition = transition;
        m_pendingPath = path;
        m_pendingSceneName = sceneName;
        m_transitionError.clear();
        return;
    }

    switch (transition)
    {
        case PendingTransition::CloseProject:
            releaseCurrentScene(true, true);
            m_showProjectLauncher = true;
            break;
        case PendingTransition::OpenProject:
            openProjectNow(path);
            break;
        case PendingTransition::OpenScene:
            openSceneNow(path.string());
            break;
        case PendingTransition::NewScene:
            if (!createNewSceneNow(sceneName, m_projectError)) m_showProjectLauncher = true;
            else m_showProjectLauncher = false;
            break;
        case PendingTransition::ExitApplication:
            releaseCurrentScene(true, true);
            m_applicationCloseReady = true;
            break;
        case PendingTransition::None:
            break;
    }
}

void EditorManager::releaseCurrentScene(bool closeProject, bool discardWorkingPackage)
{
    m_levelEditController->end();
    setEntity(nullptr);
    m_prefabEdit.reset();

    if (WorldScene* scene = SceneManager::Get().getActiveScene())
    {
        if (discardWorkingPackage && scene->m_isTemporaryPackage && !scene->m_filePath.empty())
        {
            std::error_code error;
            std::filesystem::remove_all(scene->m_filePath, error);
            if (error)
                std::cerr << "[EditorManager] Cannot remove temporary scene package "
                          << scene->m_filePath << ": " << error.message() << '\n';
        }
    }

    SceneManager::Get().replaceActiveScene(nullptr);
    if (closeProject) ProjectManager::Get().closeProject();
}

void EditorManager::completeTransition(bool saveCurrent)
{
    const PendingTransition transition = m_pendingTransition;
    const std::filesystem::path path = m_pendingPath;
    const std::string sceneName = m_pendingSceneName;

    m_transitionError.clear();
    if (saveCurrent && SceneManager::Get().getActiveScene() && !saveCurrentSceneForTransition())
    {
        m_transitionError = "The scene was not saved. Choose Save again, Don't Save, or Cancel.";
        return;
    }

    if (!saveCurrent)
        releaseCurrentScene(transition == PendingTransition::CloseProject ||
                            transition == PendingTransition::OpenProject ||
                            transition == PendingTransition::ExitApplication, true);
    else
        releaseCurrentScene(transition == PendingTransition::CloseProject ||
                            transition == PendingTransition::OpenProject ||
                            transition == PendingTransition::ExitApplication, false);

    m_pendingTransition = PendingTransition::None;
    m_pendingPath.clear();
    m_pendingSceneName.clear();

    switch (transition)
    {
        case PendingTransition::CloseProject:
            m_showProjectLauncher = true;
            break;
        case PendingTransition::OpenProject:
            openProjectNow(path);
            break;
        case PendingTransition::OpenScene:
            if (!openSceneNow(path.string()))
                m_projectError = "Не удалось открыть сцену: " + path.string();
            break;
        case PendingTransition::NewScene:
            if (!createNewSceneNow(sceneName, m_projectError))
                m_showProjectLauncher = true;
            break;
        case PendingTransition::ExitApplication:
            m_applicationCloseReady = true;
            break;
        case PendingTransition::None:
            break;
    }
}

void EditorManager::drawTransitionDialog()
{
    if (m_pendingTransition == PendingTransition::None) return;

    const ImGuiViewport* viewport = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(viewport->Pos);
    ImGui::SetNextWindowSize(ImVec2(1.0f, 1.0f));
    ImGui::Begin("##TransitionDialogHost", nullptr,
                 ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoBackground |
                 ImGuiWindowFlags_NoInputs | ImGuiWindowFlags_NoSavedSettings);
    ImGui::OpenPopup("Save Before Closing");
    ImGui::SetNextWindowPos(viewport->GetCenter(), ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
    if (ImGui::BeginPopupModal("Save Before Closing", nullptr, ImGuiWindowFlags_AlwaysAutoResize))
    {
        ImGui::TextUnformatted("Save the current scene before continuing?");
        ImGui::Spacing();
        if (!m_transitionError.empty())
        {
            ImGui::TextWrapped("%s", m_transitionError.c_str());
            ImGui::Spacing();
        }

        if (ImGui::Button("Save"))
        {
            completeTransition(true);
            if (m_pendingTransition == PendingTransition::None) ImGui::CloseCurrentPopup();
        }
        ImGui::SameLine();
        if (ImGui::Button("Don't Save"))
        {
            completeTransition(false);
            ImGui::CloseCurrentPopup();
        }
        ImGui::SameLine();
        if (ImGui::Button("Cancel"))
        {
            m_pendingTransition = PendingTransition::None;
            m_pendingPath.clear();
            m_pendingSceneName.clear();
            m_transitionError.clear();
            ImGui::CloseCurrentPopup();
        }
        ImGui::EndPopup();
    }
    ImGui::End();
}

void EditorManager::requestApplicationClose()
{
    requestTransition(PendingTransition::ExitApplication);
}

bool EditorManager::consumeApplicationCloseRequest()
{
    const bool ready = m_applicationCloseReady;
    m_applicationCloseReady = false;
    return ready;
}

void EditorManager::drawMenuBar()
{
    if (ImGui::BeginMainMenuBar())
    {
        auto activeScene = SceneManager::Get().getActiveScene();
        
        if (ImGui::BeginMenu("File"))
        {
            if (ImGui::MenuItem("Open Scene Package")) {
                const auto scenesPath = ProjectManager::Get().scenesPath().string();
                const char* path = tinyfd_selectFolderDialog("Open Scene Package", scenesPath.c_str());
                if (path != nullptr) openScene(path);
            }

            if (ImGui::MenuItem("Open Prefab...")) {
                char const * filter[1] = { "*.prefab" };
                const auto prefabsPath = (ProjectManager::Get().assetsPath() / "prefabs").string();
                const char* path = tinyfd_openFileDialog("Open Prefab", prefabsPath.c_str(), 1, filter, NULL, 0);
                if (path != nullptr) openScene(path);
            }
            
            if (ImGui::MenuItem("Save Current")) {
                saveCurrentScene();
            }
            
            if (ImGui::MenuItem("Save As..."))
            {
                if (activeScene && activeScene->isPrefabContext())
                {
                    char const * filter[1] = { "*.prefab" };
                    const auto prefabsPath = (ProjectManager::Get().assetsPath() / "prefabs").string();
                    const char* path = tinyfd_saveFileDialog("Save Prefab", prefabsPath.c_str(), 1, filter, NULL);
                    if (path != nullptr) saveCurrentSceneAs(path);
                }
                else
                {
                    char const * filter[1] = { "*.scene" };
                    const auto scenesPath = ProjectManager::Get().scenesPath().string();
                    const char* path = tinyfd_saveFileDialog("Save Scene Package", scenesPath.c_str(), 1, filter, NULL);
                    if (path != nullptr) saveCurrentSceneAs(path);
                }
            }
            
            ImGui::Separator();
            
            if (ImGui::MenuItem("Reload Scripts"))
            {
                ScriptEngine::get().HotReloadAllScripts(ProjectManager::Get().scriptsPath().string());
                
            }
            
            if (ImGui::MenuItem("New Scene"))
            {
                createNewScene();
            }

            if (ImGui::MenuItem("Close Project", nullptr, false, ProjectManager::Get().hasOpenProject()))
            {
                requestTransition(PendingTransition::CloseProject);
            }
            
            ImGui::Separator();
            
            if (ImGui::MenuItem("Open Project..."))
            {
                const char* path = tinyfd_selectFolderDialog("Open Project", ".");
                if (path) openProjectPath(path);
            }
            
            ImGui::EndMenu();
        }
        
        /*
         if (ImGui::BeginMenu("Edit"))
         {
         if (ImGui::MenuItem("Undo", "Ctrl+Z")) {}
         if (ImGui::MenuItem("Redo", "Ctrl+Y", false, false)) {} // Disabled item
         
         ImGui::Separator();
         
         if (ImGui::MenuItem("Cut", "Ctrl+X")) {}
         if (ImGui::MenuItem("Copy", "Ctrl+C")) {}
         if (ImGui::MenuItem("Paste", "Ctrl+V")) {}
         ImGui::EndMenu();
         }
         */
        
        if (ImGui::BeginMenu("View"))
        {
            for (auto panel : m_panels)
            {
                if (ImGui::MenuItem(panel->m_name.c_str(), NULL, panel->isVisible))
                {
                    panel->isVisible = !panel->isVisible;
                }
            }
            
            static bool show_demo = false;
            if (ImGui::MenuItem("Demo", NULL, show_demo))
            {
                show_demo = !show_demo;
            }
            
            if (show_demo)
            {
                ImGui::ShowDemoWindow();
            }
            
            ImGui::EndMenu();
        }
        
        
        char fps_text[32];
        snprintf(fps_text, sizeof(fps_text), "FPS: %.1f", ImGui::GetIO().Framerate);
        ImGui::SameLine(ImGui::GetWindowWidth() - 64 - 8);
        ImGui::TextColored(ImVec4(0.5f, 0.5f, 0.5f, 1.0f), "%s", fps_text);
        
        
        ImGui::EndMainMenuBar();
    }
}

void EditorManager::drawProjectLauncher()
{
    ImGuiViewport* viewport = ImGui::GetMainViewport();
    // Немного увеличим высоту окна по умолчанию, чтобы комфортно вмещать и форму, и список
    const ImVec2 size(650.0f, 600.0f);
    
    ImGui::SetNextWindowPos(
                            ImVec2(viewport->Pos.x + (viewport->Size.x - size.x) * 0.5f,
                                   viewport->Pos.y + (viewport->Size.y - size.y) * 0.5f),
                            ImGuiCond_Always);
    
    ImGui::SetNextWindowSize(size, ImGuiCond_Always);
    
    if (!ImGui::Begin("Cucumber Project Manager", nullptr, ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoCollapse))
    {
        ImGui::End();
        return;
    }
    
    // --- ВЕРХНЯЯ ПАНЕЛЬ КНОПОК ---
    if (ImGui::Button("Browse..."))
    {
        const char* path = tinyfd_selectFolderDialog("Open Project", ".");
        if (path)
        {
            m_projectError.clear();
            openProjectPath(path);
        }
    }
    
    ImGui::SameLine();
    
    static bool m_showCreateForm = false;
    
    // Кнопка переключает видимость формы создания проекта
    if (ImGui::Button("Create New..."))
    {
        m_showCreateForm = !m_showCreateForm;
        m_projectError.clear();
    }
    
    ImGui::Spacing();
    ImGui::Separator();
    ImGui::Spacing();

    if (!m_projectError.empty())
    {
        ImGui::TextColored(ImVec4(1.0f, 0.4f, 0.4f, 1.0f), "Error: %s", m_projectError.c_str());
        ImGui::Spacing();
    }
    
    // --- ДИНАМИЧЕСКАЯ ФОРМА СОЗДАНИЯ ПРОЕКТА ---
    if (m_showCreateForm)
    {
        ImGui::TextColored(ImVec4(0.3f, 0.7f, 1.0f, 1.0f), "Configure New Project");
        ImGui::Spacing();
        
        ImGui::InputText("Project name", m_projectNameBuffer, sizeof(m_projectNameBuffer));
        ImGui::InputText("Location", m_projectLocationBuffer, sizeof(m_projectLocationBuffer));
        ImGui::SameLine();
        
        if (ImGui::Button("Browse...###InlineBrowse"))
        {
            const char* path = tinyfd_selectFolderDialog("Choose project location", m_projectLocationBuffer);
            if (path)
            {
                std::snprintf(m_projectLocationBuffer, sizeof(m_projectLocationBuffer), "%s", path);
            }
        }
        
        ImGui::Spacing();
        
        if (ImGui::Button("Create & Edit", ImVec2(120, 0)))
        {
            std::string error;
            if (ProjectManager::Get().createProject(m_projectLocationBuffer, m_projectNameBuffer, error))
            {
                m_showCreateForm = false; // Закрываем форму при успехе
                openProjectPath(std::filesystem::path(m_projectLocationBuffer) / m_projectNameBuffer);
            }
            else
            {
                m_projectError = std::move(error);
            }
        }
        
        ImGui::SameLine();
        
        if (ImGui::Button("Cancel", ImVec2(80, 0)))
        {
            m_showCreateForm = false; // Просто скрываем форму
            m_projectError.clear();
        }
        
        ImGui::Spacing();
        ImGui::Separator();
        ImGui::Spacing();
    }
    
    // --- ДВУХСТРОЧНЫЙ СПИСОК ПРОЕКТОВ ---
    const auto recentProjects = ProjectManager::Get().recentProjects();
    
    if (recentProjects.empty())
    {
        ImGui::TextDisabled("No recent projects");
    }
    else
    {
        ImGui::BeginChild("RecentProjectsList", ImVec2(0, 0), true);
        
        for (const auto& projectPath : recentProjects)
        {
            std::string projectName = projectPath.filename().string();
            std::string fullPath = projectPath.string();
            std::string id = "###" + fullPath;
            
            const float itemHeight = 64.0f;
            ImVec2 selectableSize(0, itemHeight);
            
            ImGui::PushID(fullPath.c_str());
            
            // Запоминаем стартовую позицию элемента
            ImVec2 screenCursorPos = ImGui::GetCursorScreenPos();
            float initialLocalY = ImGui::GetCursorPosY();
            
            // Кликабельная область на всю высоту элемента
            if (ImGui::Selectable(id.c_str(), false, 0, selectableSize))
            {
                openProjectPath(projectPath);
            }
            
            // Переключаемся в режим "рисования поверх"
            // Используем относительный SetCursorPosY вместо абсолютного экрана, чтобы не ломать контейнер
            ImGui::SetCursorPosY(initialLocalY);
            
            // 1. ИКОНКА ПРОЕКТА
            ImGui::SetCursorScreenPos(screenCursorPos + ImVec2(4, 4));
            ImGui::Image(s_projectIcon, ImVec2(56.0f, 56.0f));
            
            // 2. НАЗВАНИЕ ПРОЕКТА
            ImGui::SetCursorScreenPos(screenCursorPos + ImVec2(76.0f, 12.0f));
            ImGui::PushFont(ImGui::GetIO().Fonts->Fonts[1]);
            ImGui::Text("%s", projectName.c_str());
            ImGui::PopFont();
            
            // 3. ПУТЬ К ПРОЕКТУ
            ImGui::SetCursorScreenPos(screenCursorPos + ImVec2(76.0f, 36.0f));
            ImGui::PushFont(ImGui::GetIO().Fonts->Fonts[2]);
            ImGui::TextDisabled("%s", fullPath.c_str());
            ImGui::PopFont();
            
            ImGui::PopID();
            
            // Возвращаем курсор в нормальный поток ImGui строго в конец текущего элемента
            ImGui::SetCursorPosY(initialLocalY + itemHeight);
            
            // Добавляем небольшой отступ между карточками проектов
            ImGui::Dummy(ImVec2(0.0f, 4.0f));
        }
        
        ImGui::EndChild();
    }
    
    ImGui::End();
}


bool EditorManager::openProjectPath(const std::filesystem::path& path)
{
    if (ProjectManager::Get().hasOpenProject() || SceneManager::Get().getActiveScene())
    {
        requestTransition(PendingTransition::OpenProject, path);
        return true;
    }
    return openProjectNow(path);
}

bool EditorManager::openProjectNow(const std::filesystem::path& path)
{
    m_projectError.clear();
    std::string error;
    auto& projectManager = ProjectManager::Get();
    
    if (!projectManager.openProject(path, error))
    {
        m_projectError = std::move(error);
        m_showProjectLauncher = true;
        return false;
    }
    
    if (!ScriptEngine::get().init(projectManager.scriptsPath().string()))
    {
        m_projectError = "Не удалось инициализировать AngelScript для проекта.";
        m_showProjectLauncher = true;
        return false;
    }
    
    if (!ScriptEngine::get().CompileAllScripts(projectManager.scriptsPath().string()))
    {
        m_projectError = "Не удалось скомпилировать скрипты проекта.";
        m_showProjectLauncher = true;
        return false;
    }
    
    bool sceneOpened = true;
    
    if (projectManager.startScene().empty())
    {
        if (!createNewSceneNow("Untitled", error))
        {
            m_projectError = std::move(error);
            m_showProjectLauncher = true;
            return false;
        }
    }
    else
    {
        const auto scenePath = projectManager.resolveProjectPath(projectManager.startScene());
        sceneOpened = openSceneNow(scenePath.string());
    }
    
    if (!sceneOpened)
    {
        m_projectError = "Не удалось загрузить стартовую сцену проекта.";
        m_showProjectLauncher = true;
        return false;
    }
    
    m_pAssetsPanel->setRootPath(projectManager.assetsPath());
    
    m_projectError.clear();
    m_showProjectLauncher = false;
    
    return true;
}

EditorCamera& EditorManager::editorCamera()
{
    return m_pViewportPanel->viewport().camera();
}

void EditorManager::resetEditorCamera()
{
    editorCamera() = EditorCamera{};
}

void EditorManager::drawPanels()
{
    TextureLibrary::Get().pumpPreviews(static_cast<uint64_t>(ImGui::GetFrameCount()));
    
    for (auto panel : m_panels)
    {
        if (panel->isVisible)
        {
            panel->draw();
        }
    }
    
    DrawScriptConsoleWindow();
}

void EditorManager::setEntity(Entity *entity)
{
    m_pInspectorPanel->setEntity(entity);
    m_pHierarchyPanel->setEntity(entity);
    
    for (auto* panel : m_viewportPanels)
    {
        panel->setEntity(entity);
    }
}

void EditorManager::setLevelSelected(bool selected)
{
    setEntity(nullptr);
    m_pInspectorPanel->setLevelSelected(selected);
    m_pHierarchyPanel->setLevelSelected(selected);
}

void EditorManager::drawEntityCreationMenu(WorldScene& scene, const glm::vec3& position)
{
    Entity* created = nullptr;
    
    if (ImGui::MenuItem("Empty"))       created = EntityFactory::CreateEmpty(scene, position);
    if (ImGui::MenuItem("Light"))       created = EntityFactory::CreateLight(scene, position);
    
    if (created) setEntity(created);
}

static void DrawScriptConsoleWindow()
{
    ImGui::Begin(ICON_MDI_CONSOLE " Script Console###Script Console");
    
    if (ImGui::Button(ICON_MDI_TRASH_CAN " Clear")) {
        ScriptEngine::get().ClearLogs();
    }
    
    ImGui::Separator();
    
    const auto& logs = ScriptEngine::get().GetLogMessages();
    
    ImGui::BeginChild("ScrollingRegion", ImVec2(0, -ImGui::GetFrameHeightWithSpacing()), true);
    
    ImGuiListClipper clipper;
    clipper.Begin(static_cast<int>(logs.size()));
    
    while (clipper.Step())
    {
        for (int i = clipper.DisplayStart; i < clipper.DisplayEnd; i++)
        {
            const auto& log = logs[i];
            
            ImVec4 color = ImVec4(1.0f, 1.0f, 1.0f, 1.0f); // Белый по умолчанию (Info)
            const char* prefix = "[INFO]";
            
            if (log.type == ScriptLogType::Warning) {
                color = ImVec4(1.0f, 0.8f, 0.2f, 1.0f); // Желтый (Warning)
                prefix = "[WARN]";
            }
            else if (log.type == ScriptLogType::Error) {
                color = ImVec4(1.0f, 0.4f, 0.4f, 1.0f); // Красный (Error)
                prefix = "[ERRO]";
            }
            else if (log.type == ScriptLogType::ScriptPrint) {
                color = ImVec4(0.4f, 1.0f, 0.4f, 1.0f); // Светло-зеленый для print()
                prefix = "[SCRIPT]";
            }
            
            ImGui::PushStyleColor(ImGuiCol_Text, color);
            
            if (log.type == ScriptLogType::ScriptPrint)
            {
                ImGui::TextWrapped("%s %s", prefix, log.text.c_str());
            }
            else
            {
                ImGui::TextWrapped("%s %s(%d, %d): %s",
                                   prefix,
                                   log.section.c_str(),
                                   log.row,
                                   log.col,
                                   log.text.c_str()
                                   );
            }
            
            ImGui::PopStyleColor();
        }
    }
    ImGui::EndChild();
    
    ImGui::End();
}

static ImTextureID LoadTextureFromFile(const char* filename)
{
    int width = 0, height = 0, channels = 0;
    // Декодируем PNG/JPG в сырой массив пикселей (RGBA)
    unsigned char* data = stbi_load(filename, &width, &height, &channels, 4);
    if (data == nullptr) return 0;
    
    // Создаем текстуру в OpenGL
    GLuint textureID;
    glGenTextures(1, &textureID);
    glBindTexture(GL_TEXTURE_2D, textureID);
    
    // Настраиваем фильтрацию (чтобы иконка не размывалась при изменении размеров)
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    
    // Загружаем пиксели в видеопамять
    glTexImage2D(GL_TEXTURE_2D, 0, GL_SRGB_ALPHA, width, height, 0, GL_RGBA, GL_UNSIGNED_BYTE, data);
    
    // Освобождаем память процессора, так как картинка уже на видеокарте
    stbi_image_free(data);
    
    // Приводим GLuint к типу ImTextureID, который ждет ImGui
    return (ImTextureID)(intptr_t)textureID;
}
