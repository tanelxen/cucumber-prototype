//
//  ProjectManager.h
//  Cucumber
//
//  Created by Fedor Artemenkov on 15.10.26.
//

#pragma once

#include <filesystem>
#include <string>
#include <vector>

#include "../vendor/json.hpp"

class ProjectManager
{
public:
    static ProjectManager& Get();

    bool openProject(const std::filesystem::path& path, std::string& error);
    void closeProject();
    // Creates the project files; the editor opens it separately after creation.
    bool createProject(const std::filesystem::path& parentPath, const std::string& name, std::string& error);
    bool createWorkingScenePath(std::filesystem::path& outPath, std::string& error) const;

    bool hasOpenProject() const { return !m_projectPath.empty(); }
    const std::filesystem::path& projectPath() const { return m_projectPath; }
    const std::string& projectName() const { return m_projectName; }
    const std::string& startScene() const { return m_startScene; }
    
    std::filesystem::path assetsPath() const { return m_projectPath / "assets"; }
    std::filesystem::path scriptsPath() const { return assetsPath() / "scripts"; }
    std::filesystem::path scenesPath() const { return assetsPath() / "scenes"; }
    std::filesystem::path workingScenesPath() const { return m_projectPath / ".cucumber" / "working-scenes"; }
    
    std::filesystem::path resolveProjectPath(const std::filesystem::path& path) const;
    std::string makeProjectRelative(const std::filesystem::path& path) const;
    std::string makeAssetsRelative(const std::filesystem::path& path) const;
    std::vector<std::filesystem::path> recentProjects() const { return m_recentProjects; }

private:
    ProjectManager();

    bool loadProjectFile(const std::filesystem::path& projectPath, std::string& error);
    void addRecentProject(const std::filesystem::path& path);
    void saveRecentProjects() const;
    std::filesystem::path recentProjectsFile() const;

    std::filesystem::path m_projectPath;
    std::string m_projectName;
    std::string m_startScene;
    nlohmann::json m_projectData;
    std::vector<std::filesystem::path> m_recentProjects;
};
