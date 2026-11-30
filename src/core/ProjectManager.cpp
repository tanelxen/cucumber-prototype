//
//  ProjectManager.cpp
//  Cucumber
//
//  Created by Fedor Artemenkov on 15.10.26.
//

#include "ProjectManager.h"
#include "assets/TextureManager.h"
#include "level/LevelDocumentIO.h"
#include "core/UID.h"

#include <algorithm>
#include <cstdlib>
#include <fstream>
#include <iostream>

ProjectManager& ProjectManager::Get()
{
    static ProjectManager instance;
    return instance;
}

ProjectManager::ProjectManager()
{
    std::ifstream file(recentProjectsFile());
    if (!file.is_open()) return;

    try
    {
        nlohmann::json recent;
        file >> recent;
        
        if (!recent.is_array()) return;

        for (const auto& path : recent)
        {
            if (!path.is_string()) continue;
            std::filesystem::path projectPath = path.get<std::string>();
            
            if (std::filesystem::exists(projectPath / "project.json")) {
                m_recentProjects.push_back(std::move(projectPath));
            }
        }
    }
    catch (const nlohmann::json::exception& exception)
    {
        std::cerr << "[ProjectManager] Failed to read recent projects: " << exception.what() << std::endl;
    }
}

std::filesystem::path ProjectManager::recentProjectsFile() const
{
#ifdef _WIN32
    const char* appData = std::getenv("APPDATA");
    if (appData) return std::filesystem::path(appData) / "Cucumber" / "recent_projects.json";
#endif
    const char* home = std::getenv("HOME");
    if (home) return std::filesystem::path(home) / ".config" / "Cucumber" / "recent_projects.json";
    return std::filesystem::current_path() / "recent_projects.json";
}

void ProjectManager::saveRecentProjects() const
{
    const auto path = recentProjectsFile();
    std::error_code error;
    std::filesystem::create_directories(path.parent_path(), error);
    
    if (error)
    {
        std::cerr << "[ProjectManager] Failed to create recent-projects directory: " << error.message() << std::endl;
        return;
    }

    nlohmann::json recent = nlohmann::json::array();
    
    for (const auto& projectPath : m_recentProjects) {
        recent.push_back(projectPath.string());
    }

    std::ofstream file(path);
    if (!file || !(file << recent.dump(2))) {
        std::cerr << "[ProjectManager] Failed to save recent projects to " << path << std::endl;
    }
}

void ProjectManager::addRecentProject(const std::filesystem::path& path)
{
    m_recentProjects.erase(std::remove(m_recentProjects.begin(), m_recentProjects.end(), path), m_recentProjects.end());
    m_recentProjects.insert(m_recentProjects.begin(), path);
    
    if (m_recentProjects.size() > 20) m_recentProjects.resize(20);
    
    saveRecentProjects();
}

bool ProjectManager::loadProjectFile(const std::filesystem::path& projectPath, std::string& error)
{
    const auto filePath = projectPath / "project.json";
    std::ifstream file(filePath);
    
    if (!file)
    {
        error = "Не удалось открыть " + filePath.string();
        return false;
    }

    nlohmann::json data;
    
    try
    {
        file >> data;
    }
    catch (const nlohmann::json::exception& exception)
    {
        error = "Некорректный project.json: " + std::string(exception.what());
        return false;
    }

    if (!data.is_object())
    {
        error = "project.json должен содержать JSON-объект.";
        return false;
    }

    if (data.contains("start_scene") && !data["start_scene"].is_string())
    {
        error = "Поле start_scene должно быть строкой.";
        return false;
    }
    if (data.contains("editor") && !data["editor"].is_object())
    {
        error = "Поле editor должно быть JSON-объектом.";
        return false;
    }
    if (data.contains("name") && !data["name"].is_string())
    {
        error = "Поле name должно быть строкой.";
        return false;
    }

    std::string startScene = data.value("start_scene", "");
    if (!startScene.empty())
    {
        const auto startScenePath = projectPath / startScene;
        std::error_code sceneError;
        if (!std::filesystem::is_directory(startScenePath, sceneError))
        {
            error = "Стартовая сцена должна быть каталогом пакета .scene: " + startScenePath.string();
            return false;
        }
        if (!std::filesystem::exists(startScenePath / "manifest.json", sceneError))
        {
            error = "В пакете стартовой сцены отсутствует manifest.json: " + startScenePath.string();
            return false;
        }
    }

    m_projectPath = projectPath;
    m_projectName = data.value("name", projectPath.filename().string());
    m_startScene = std::move(startScene);
    m_projectData = std::move(data);
    
    return true;
}

bool ProjectManager::openProject(const std::filesystem::path& path, std::string& error)
{
    std::error_code filesystemError;
    const auto projectPath = std::filesystem::weakly_canonical(path, filesystemError);
    if (filesystemError || !std::filesystem::is_directory(projectPath))
    {
        error = "Выбранная папка проекта недоступна.";
        return false;
    }

    if (!loadProjectFile(projectPath, error)) return false;
    addRecentProject(projectPath);
    
    TextureManager::Get().init(assetsPath());
    
    return true;
}

void ProjectManager::closeProject()
{
    m_projectPath.clear();
    m_projectName.clear();
    m_startScene.clear();
    m_projectData = nlohmann::json::object();
}

bool ProjectManager::createWorkingScenePath(std::filesystem::path& outPath, std::string& error) const
{
    if (!hasOpenProject())
    {
        error = "Open a project before creating a scene.";
        return false;
    }

    const auto workingPath = workingScenesPath();
    std::error_code filesystemError;
    std::filesystem::create_directories(workingPath, filesystemError);
    if (filesystemError)
    {
        error = "Не удалось создать каталог временных сцен: " + filesystemError.message();
        return false;
    }

    for (int attempt = 0; attempt < 8; ++attempt)
    {
        const auto candidate = workingPath / (std::to_string(UID().m_value) + ".scene");
        if (!std::filesystem::exists(candidate, filesystemError) && !filesystemError)
        {
            outPath = candidate;
            return true;
        }
        if (filesystemError) break;
    }

    error = filesystemError
        ? "Не удалось выбрать путь временной сцены: " + filesystemError.message()
        : "Не удалось подобрать уникальный путь временной сцены.";
    return false;
}

bool ProjectManager::createProject(const std::filesystem::path& parentPath, const std::string& name, std::string& error)
{
    if (name.empty() || name == "." || name == ".." || name.find_first_of("/\\") != std::string::npos)
    {
        error = "Укажите корректное имя проекта.";
        return false;
    }

    const auto projectPath = parentPath / name;
    
    if (std::filesystem::exists(projectPath))
    {
        error = "Папка уже существует: " + projectPath.string();
        return false;
    }

    std::error_code filesystemError;
    std::filesystem::create_directories(projectPath / "assets" / "scenes", filesystemError);
    
    if (!filesystemError) std::filesystem::create_directories(projectPath / "assets" / "prefabs", filesystemError);
    if (!filesystemError) std::filesystem::create_directories(projectPath / "assets" / "scripts", filesystemError);
    if (!filesystemError) std::filesystem::create_directories(projectPath / "assets" / "textures", filesystemError);
    if (!filesystemError) std::filesystem::create_directories(projectPath / "assets" / "meshes", filesystemError);
    if (!filesystemError) std::filesystem::create_directories(projectPath / "assets" / "sounds", filesystemError);
    
    if (filesystemError)
    {
        error = "Не удалось создать папки проекта: " + filesystemError.message();
        return false;
    }

    const std::string startScene = "assets/scenes/main.scene";
    const auto scenePackagePath = projectPath / startScene;
    std::filesystem::create_directories(scenePackagePath, filesystemError);
    if (filesystemError)
    {
        error = "Не удалось создать пакет стартовой сцены: " + filesystemError.message();
        return false;
    }

    {
        const nlohmann::json sceneData = {
            { "type", "scene" },
            { "entities", nlohmann::json::array() }
        };
        std::ofstream scene(scenePackagePath / "entities.json");
        if (!scene || !(scene << sceneData.dump(4)))
        {
            error = "Не удалось создать стартовую сцену.";
            return false;
        }
    }
    {
        std::string levelError;
        if (!LevelDocumentIO::Save(scenePackagePath / "level.json", LevelDocument{}, levelError))
        {
            error = "Не удалось создать пустой уровень: " + levelError;
            return false;
        }
    }
    {
        const nlohmann::json manifest = {
            { "format", "cucumber.scene" },
            { "version", 1 },
            { "entities", "entities.json" },
            { "level", "level.json" },
            { "lightmap", nullptr },
            { "navmesh", nullptr },
            { "editor", "editor.json" }
        };
        std::ofstream file(scenePackagePath / "manifest.json");
        if (!file || !(file << manifest.dump(2)))
        {
            error = "Не удалось создать manifest стартовой сцены.";
            return false;
        }
    }

    nlohmann::json project = {
        {"name", name},
        {"start_scene", startScene}
    };
    {
        std::ofstream file(projectPath / "project.json");
        if (!file || !(file << project.dump(4)))
        {
            error = "Не удалось создать project.json.";
            return false;
        }
    }

    return true;
}

std::filesystem::path ProjectManager::resolveProjectPath(const std::filesystem::path& path) const
{
    if (path.is_absolute() || !hasOpenProject()) return path;
    return m_projectPath / path;
}

std::string ProjectManager::makeProjectRelative(const std::filesystem::path& path) const
{
    if (!hasOpenProject() || path.empty()) return path.generic_string();
    
    std::error_code error;
    const auto relativePath = std::filesystem::relative(path, m_projectPath, error);
    
    return error ? path.generic_string() : relativePath.generic_string();
}

std::string ProjectManager::makeAssetsRelative(const std::filesystem::path& path) const
{
    if (!hasOpenProject() || path.empty()) return path.generic_string();

    std::error_code error;
    const auto relativePath = std::filesystem::relative(resolveProjectPath(path), assetsPath(), error);

    return error ? path.generic_string() : relativePath.generic_string();
}
