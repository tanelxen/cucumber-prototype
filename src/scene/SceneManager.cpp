//
//  SceneManager.cpp
//  Cucumber
//
//  Created by Fedor Artemenkov on 05.10.26.
//

#include "SceneManager.h"
#include "World.h"
#include "SceneSerializer.h"
#include "Entity.h"

#include "../vendor/json.hpp"

#include <iostream>

static nlohmann::json s_levelSnapshot;

SceneManager& SceneManager::Get()
{
    static SceneManager instance;
    return instance;
}

void SceneManager::createNewScene(const std::string& name)
{
    auto scene = std::make_unique<WorldScene>();
    replaceActiveScene(std::move(scene));
    m_activeScene->m_type = SceneType::Level;
    m_activeScene->m_filePath = name;
}

std::unique_ptr<WorldScene> SceneManager::loadSceneFile(const std::string& filePath)
{
    auto newScene = std::make_unique<WorldScene>();

    if (SceneSerializer::LoadFile(newScene.get(), filePath))
    {
        return newScene;
    }
    return nullptr;
}

void SceneManager::replaceActiveScene(std::unique_ptr<WorldScene> scene)
{
    s_levelSnapshot.clear();
    m_activeScene = std::move(scene);
}

bool SceneManager::openFile(const std::string& filePath)
{
    auto newScene = loadSceneFile(filePath);
    if (!newScene) return false;
    replaceActiveScene(std::move(newScene));
    return true;
}

void SceneManager::saveCurrentAs(const std::string& filename)
{
    if (!m_activeScene) return;
    
    if (m_activeScene->isPrefabContext())
    {
        Entity* rootEntity = nullptr;
        
        for (const auto& ent : m_activeScene->m_entities)
        {
            if (!ent->getParent()) { rootEntity = ent.get(); break; }
        }
        
        if (rootEntity)
        {
            SceneSerializer::SavePrefabSource(m_activeScene.get(), rootEntity, filename);
        }
    }
    else
    {
        SceneSerializer::SaveScene(m_activeScene.get(), filename);
    }
}

void SceneManager::saveCurrent()
{
    if (!m_activeScene || m_activeScene->m_filePath.empty()) return;
    
    if (m_activeScene->isPrefabContext())
    {
        Entity* rootEntity = nullptr;
        
        for (const auto& ent : m_activeScene->m_entities)
        {
            if (!ent->getParent()) { rootEntity = ent.get(); break; }
        }
        
        if (rootEntity)
        {
            SceneSerializer::SavePrefabSource(m_activeScene.get(), rootEntity, m_activeScene->m_filePath);
        }
    }
    else
    {
        SceneSerializer::SaveScene(m_activeScene.get(), m_activeScene->m_filePath);
    }
}

// =================================================================
// РЕЖИМ СИМУЛЯЦИИ (PLAY MODE)
// =================================================================
void SceneManager::startSimulation()
{
    if (!m_activeScene || m_activeScene->isSimulationMode()) return;
    
    std::cout << "[SceneManager] Создание снапшота сцены и запуск симуляции..." << std::endl;
    
    // 1. Сериализуем ТЕКУЩУЮ сцену редактора в JSON-объект в памяти
    s_levelSnapshot.clear();
    SceneSerializer::SaveSceneToMemory(m_activeScene.get(), s_levelSnapshot);
    
    // 2. Включаем режим игры на текущей сцене
    m_activeScene->startSimulation();
}

void SceneManager::stopSimulation()
{
    if (!m_activeScene || !m_activeScene->isSimulationMode()) return;
    
    std::cout << "[SceneManager] Остановка симуляции и восстановление сцены..." << std::endl;
    const std::string sceneFilePath = m_activeScene->m_filePath;
    
    // Восстанавливаем сцену редактора в чистую память из сохраненного снапшота
    auto restoredScene = std::make_unique<WorldScene>();
    
    // Передаем JSON-снапшот в сериализатор
    if (SceneSerializer::LoadSceneFromMemory(restoredScene.get(), s_levelSnapshot))
    {
        restoredScene->m_filePath = sceneFilePath;
        m_activeScene = std::move(restoredScene);
        m_activeScene->stopSimulation(); // Возвращаем режим редактора
    }
    
    s_levelSnapshot.clear();
}
