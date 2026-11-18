//
//  SceneManager.hpp
//  Cucumber
//
//  Created by Fedor Artemenkov on 05.10.26.
//

#pragma once

#include <memory>
#include <string>

class WorldScene;

class SceneManager
{
public:
    static SceneManager& Get();
    
    SceneManager(const SceneManager&) = delete;
    SceneManager& operator=(const SceneManager&) = delete;
    
    WorldScene* getActiveScene() { return m_activeScene.get(); }
    
    std::unique_ptr<WorldScene> loadSceneFile(const std::string& filePath);
    void replaceActiveScene(std::unique_ptr<WorldScene> scene);
    void createNewScene(const std::string& name = "Untitled");
    bool openFile(const std::string& filePath);
    void saveCurrentAs(const std::string& filename);
    void saveCurrent();
    
    // Режим Симуляции (Play Mode)
    void startSimulation();
    void stopSimulation();
    
private:
    std::unique_ptr<WorldScene> m_activeScene = nullptr;
    
    SceneManager() = default;
};
