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
#include "level/Level.h"
#include "core/ProjectManager.h"

#include "../vendor/json.hpp"

#include <iostream>
#include <filesystem>

static nlohmann::json s_levelSnapshot;

SceneManager& SceneManager::Get()
{
    static SceneManager instance;
    return instance;
}

bool SceneManager::createNewScene(const std::string& name, std::string& error)
{
    std::filesystem::path packagePath;
    if (!ProjectManager::Get().createWorkingScenePath(packagePath, error)) return false;

    auto scene = std::make_unique<WorldScene>();
    scene->m_type = SceneType::Level;
    scene->m_name = name;
    scene->m_filePath = packagePath.string();
    scene->m_isTemporaryPackage = true;
    if (!SceneSerializer::SaveScene(scene.get(), scene->m_filePath))
    {
        error = "Не удалось создать пакет временной сцены.";
        std::error_code cleanupError;
        std::filesystem::remove_all(packagePath, cleanupError);
        return false;
    }

    replaceActiveScene(std::move(scene));
    return true;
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

std::unique_ptr<WorldScene> SceneManager::takeActiveScene()
{
    s_levelSnapshot.clear();
    return std::move(m_activeScene);
}

bool SceneManager::openFile(const std::string& filePath)
{
    auto newScene = loadSceneFile(filePath);
    if (!newScene) return false;
    replaceActiveScene(std::move(newScene));
    return true;
}

bool SceneManager::saveCurrentAs(const std::string& filename)
{
    if (!m_activeScene) return false;
    
    if (m_activeScene->isPrefabContext())
    {
        Entity* rootEntity = nullptr;
        
        for (const auto& ent : m_activeScene->m_entities)
        {
            if (!ent->getParent()) { rootEntity = ent.get(); break; }
        }
        
        if (rootEntity)
        {
            return SceneSerializer::SavePrefabSource(m_activeScene.get(), rootEntity, filename);
        }
        return false;
    }
    std::filesystem::path packagePath(filename);
    if (packagePath.extension() != ".scene") packagePath += ".scene";

    const std::filesystem::path sourcePackage(m_activeScene->m_filePath);
    const bool isTemporaryPackage = m_activeScene->m_isTemporaryPackage;
    bool promotedByRename = false;
    bool targetCreatedForPromotion = false;
    if (!sourcePackage.empty() && std::filesystem::is_directory(sourcePackage))
    {
        const auto sourceAbsolute = std::filesystem::absolute(sourcePackage).lexically_normal();
        const auto targetAbsolute = std::filesystem::absolute(packagePath).lexically_normal();
        if (sourceAbsolute != targetAbsolute)
        {
            std::error_code error;
            if (isTemporaryPackage && !std::filesystem::exists(packagePath, error) && !error)
            {
                if (!packagePath.parent_path().empty())
                    std::filesystem::create_directories(packagePath.parent_path(), error);
                if (error)
                {
                    std::cerr << "[SceneManager] Cannot create scene directory "
                              << packagePath.parent_path() << ": " << error.message() << '\n';
                    return false;
                }

                if (!SceneSerializer::SaveScene(m_activeScene.get(), sourcePackage.string())) return false;
                std::filesystem::rename(sourcePackage, packagePath, error);
                if (!error)
                {
                    promotedByRename = true;
                }
                else if (error == std::make_error_code(std::errc::cross_device_link))
                {
                    error.clear();
                    std::filesystem::copy(sourcePackage, packagePath,
                                          std::filesystem::copy_options::recursive, error);
                    if (error)
                    {
                        std::cerr << "[SceneManager] Cannot copy working scene package to "
                                  << packagePath << ": " << error.message() << '\n';
                        std::error_code cleanupError;
                        std::filesystem::remove_all(packagePath, cleanupError);
                        return false;
                    }
                    targetCreatedForPromotion = true;
                }
                else
                {
                    std::cerr << "[SceneManager] Cannot promote working scene package to "
                              << packagePath << ": " << error.message() << '\n';
                    return false;
                }
            }
            else
            {
                if (error)
                {
                    std::cerr << "[SceneManager] Cannot inspect target scene package "
                              << packagePath << ": " << error.message() << '\n';
                    return false;
                }
                std::filesystem::create_directories(packagePath, error);
                if (error)
                {
                    std::cerr << "[SceneManager] Cannot create scene package " << packagePath
                              << ": " << error.message() << '\n';
                    return false;
                }

                for (const char* assetName : { "lightmap.bin", "navmesh.bin" })
                {
                    const auto sourceAsset = sourcePackage / assetName;
                    const auto targetAsset = packagePath / assetName;
                    if (std::filesystem::exists(sourceAsset))
                    {
                        std::filesystem::copy_file(sourceAsset, targetAsset,
                                                   std::filesystem::copy_options::overwrite_existing, error);
                        if (error)
                        {
                            std::cerr << "[SceneManager] Cannot copy " << sourceAsset << " to "
                                      << targetAsset << ": " << error.message() << '\n';
                            return false;
                        }
                    }
                    else
                    {
                        std::filesystem::remove(targetAsset, error);
                        if (error)
                        {
                            std::cerr << "[SceneManager] Cannot remove stale package asset "
                                      << targetAsset << ": " << error.message() << '\n';
                            return false;
                        }
                    }
                }
            }
        }
    }

    if (!promotedByRename && !SceneSerializer::SaveScene(m_activeScene.get(), packagePath.string()))
    {
        if (targetCreatedForPromotion)
        {
            std::error_code cleanupError;
            std::filesystem::remove_all(packagePath, cleanupError);
        }
        return false;
    }

    m_activeScene->m_filePath = packagePath.string();
    m_activeScene->m_name = packagePath.stem().string();
    const bool packageLocationChanged =
        sourcePackage.empty() ||
        std::filesystem::absolute(sourcePackage).lexically_normal() !=
            std::filesystem::absolute(packagePath).lexically_normal();
    if (packageLocationChanged) m_activeScene->m_isTemporaryPackage = false;
    if (auto* level = m_activeScene->getLevel())
    {
        level->refreshLightmapCache();
        level->markSaved();
    }

    if (isTemporaryPackage && !promotedByRename && packageLocationChanged)
    {
        std::error_code cleanupError;
        std::filesystem::remove_all(sourcePackage, cleanupError);
        if (cleanupError)
        {
            std::cerr << "[SceneManager] Cannot remove promoted working scene package "
                      << sourcePackage << ": " << cleanupError.message() << '\n';
        }
    }
    return true;
}

bool SceneManager::saveCurrent()
{
    if (!m_activeScene || m_activeScene->m_filePath.empty()) return false;
    
    if (m_activeScene->isPrefabContext())
    {
        Entity* rootEntity = nullptr;
        
        for (const auto& ent : m_activeScene->m_entities)
        {
            if (!ent->getParent()) { rootEntity = ent.get(); break; }
        }
        
        if (rootEntity)
        {
            return SceneSerializer::SavePrefabSource(m_activeScene.get(), rootEntity, m_activeScene->m_filePath);
        }
        return false;
    }
    const bool saved = SceneSerializer::SaveScene(m_activeScene.get(), m_activeScene->m_filePath);
    if (saved && m_activeScene->getLevel()) m_activeScene->getLevel()->markSaved();
    return saved;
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
    const std::string sceneName = m_activeScene->m_name;
    const bool isTemporaryPackage = m_activeScene->m_isTemporaryPackage;
    
    // Восстанавливаем сцену редактора в чистую память из сохраненного снапшота
    auto restoredScene = std::make_unique<WorldScene>();
    
    // Передаем JSON-снапшот в сериализатор
    if (SceneSerializer::LoadSceneFromMemory(restoredScene.get(), s_levelSnapshot))
    {
        restoredScene->m_filePath = sceneFilePath;
        restoredScene->m_name = sceneName;
        restoredScene->m_isTemporaryPackage = isTemporaryPackage;
        if (auto* level = restoredScene->getLevel()) level->refreshLightmapCache();
        m_activeScene = std::move(restoredScene);
        m_activeScene->stopSimulation(); // Возвращаем режим редактора
    }
    
    s_levelSnapshot.clear();
}
