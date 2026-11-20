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
    std::unique_ptr<WorldScene> takeActiveScene();
    void replaceActiveScene(std::unique_ptr<WorldScene> scene);
    bool createNewScene(const std::string& name, std::string& error);
    bool openFile(const std::string& filePath);
    bool saveCurrentAs(const std::string& filename);
    bool saveCurrent();
    
    // Режим Симуляции (Play Mode)
    void startSimulation();
    void stopSimulation();
    
private:
    std::unique_ptr<WorldScene> m_activeScene = nullptr;
    
    SceneManager() = default;
};
