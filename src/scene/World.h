//
//  WorldScene.h
//  Cucumber
//
//  Created by Fedor Artemenkov on 12.05.25.
//

#pragma once

#include "core/UID.h"

#include "CameraManager.h"
#include "renderer/ViewDesc.h"

#include <string>
#include <vector>
#include <memory>
#include <glm/glm.hpp>

class Viewport;

class Entity;
class Component;
class CollisionComponent;
class CameraComponent;
class Level;

enum class SceneType
{
    Level,    // Обычный игровой уровень (.scene)
    Prefab    // Префаб в режиме изолированного редактирования исходника (.prefab)
};

class WorldScene
{
public:
    WorldScene();
    ~WorldScene();
    
    void update(float dt);
    
    bool isSimulationMode() { return m_isSimulationMode; }
    void startSimulation();
    void stopSimulation();
    
    void clear();
    void awake();
    
    void registerComponent(Component* component);
    
    void queueComponentDestruction(Component* component);
    void queueEntityDestruction(Entity* entity);
    
    void lineTrace(struct RaycastHit& outHit,
                   const glm::vec3& start,
                   const glm::vec3& direction,
                   float maxDistance,
                   Entity* ignoreEntity,
                   uint32_t mask = 0xFFFFFFFF) const;
    
    // Открыто для удобства редактора
    std::vector<std::unique_ptr<Entity>> m_entities;
    
    Entity* findEntityByName(const std::string& name);
    Entity* findEntityByUID(const UID& uid);
    std::vector<Entity*> findEntitiesWithTag(const std::string& tag) const;
    std::vector<Entity*> findEntitiesWithAnyTag(const std::vector<std::string>& tags) const;
    std::vector<Entity*> findEntitiesWithAllTags(const std::vector<std::string>& tags) const;
    Entity* findFirstEntityWithTag(const std::string& tag) const;
    Entity* findFirstEntityWithAnyTag(const std::vector<std::string>& tags) const;
    Entity* findFirstEntityWithAllTags(const std::vector<std::string>& tags) const;
    
public:
    SceneType m_type = SceneType::Level; // По умолчанию сцена — это уровень
    std::string m_filePath = "";         // Путь к каталогу пакета сцены или файлу префаба
    std::string m_name = "Untitled";
    bool m_isTemporaryPackage = false;
    
    bool isPrefabContext() const { return m_type == SceneType::Prefab; }
    
public:
    CameraManager& cameras() { return m_cameras; }
    const CameraManager& cameras() const { return m_cameras; }
        
    // Оставлены как тонкие обёртки, чтобы не ломать скрипты/редактор:
    void switchCamera(CameraComponent* c)     { m_cameras.setPrimary(c); }
    void setPrimaryCamera(CameraComponent* c) { m_cameras.setPrimary(c); }
    std::vector<CameraComponent*> getCameraComponents() { return m_cameras.all(); }
    bool hasActiveSceneCamera() const { return m_isSimulationMode && m_cameras.hasActive(); }
    
    Level* getLevel() const { return m_level.get(); }
    Level& ensureLevel();
    
private:
    std::vector<Component*> m_globalUpdatables;
    std::vector<Component*> m_allComponents;
    std::vector<CollisionComponent*> m_globalColliders;
    
    void cleanupDeadComponents();
    void cleanupDeadEntities();
    
    void unregisterComponent(Component* component);
    
    std::vector<Component*> m_componentsToDestroy;
    std::vector<Entity*> m_entitiesToDestroy;
    
    bool m_isSimulationMode = false;
    
    std::unique_ptr<Level> m_level;
    
    CameraManager m_cameras;
};
