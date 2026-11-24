//
//  SceneSerializer.cpp
//  Cucumber
//
//  Created by Fedor Artemenkov on 05.10.26.
//

#include "SceneSerializer.h"

#include "SceneManager.h"
#include "World.h"

#include "Entity.h"
#include "ExposedProperty.h"
#include "components/TransformComponent.h"
#include "components/ColliderComponent.h"
#include "components/MovementComponent.h"
#include "components/AnimatorComponent.h"
#include "components/ScriptComponent.h"
#include "components/CameraComponent.h"
#include "components/AudioComponent.h"
#include "components/LightComponent.h"
#include "components/MeshComponent.h"
#include "components/RigidbodyComponent.h"
#include "level/Level.h"
#include "level/LevelDocumentIO.h"

#include "assets/ModelLoader.h"
#include "core/ProjectManager.h"

#include "../vendor/json_fwd.hpp"
#include <fstream>
#include <iostream>
#include <filesystem>
#include <cmath>
#include <unordered_set>

namespace
{
    bool ReadJsonFile(const std::filesystem::path& path, nlohmann::json& out)
    {
        std::ifstream file(path);
        if (!file.is_open())
        {
            std::cerr << "[SceneSerializer] Cannot open " << path << '\n';
            return false;
        }
        try
        {
            file >> out;
        }
        catch (const nlohmann::json::exception& error)
        {
            std::cerr << "[SceneSerializer] Invalid JSON in " << path << ": " << error.what() << '\n';
            return false;
        }
        return true;
    }

    bool ReadPackageFile(const nlohmann::json& manifest, const char* key,
                         const char* expectedName, bool nullable,
                         std::filesystem::path& out)
    {
        if (!manifest.contains(key) || manifest[key].is_null())
        {
            if (nullable) return true;
            std::cerr << "[SceneSerializer] Package manifest is missing '" << key << "'\n";
            return false;
        }
        if (!manifest[key].is_string() || manifest[key].get<std::string>() != expectedName)
        {
            std::cerr << "[SceneSerializer] Unsupported '" << key << "' entry in package manifest\n";
            return false;
        }
        out = expectedName;
        return true;
    }

    void LoadEntityTags(const nlohmann::json& entityJson, Entity* entity)
    {
        if (!entityJson.contains("tags") || !entityJson["tags"].is_array()) return;
        std::vector<std::string> tags;
        for (const auto& tag : entityJson["tags"])
        {
            if (tag.is_string())
                tags.push_back(tag.get<std::string>());
        }
        entity->setTags(tags);
    }
}

bool SceneSerializer::LoadFile(WorldScene* scene, const std::string& filename)
{
    nlohmann::json rootJson;
    const std::filesystem::path filePath(filename);

    if (std::filesystem::is_directory(filePath))
    {
        const auto manifestPath = filePath / "manifest.json";
        if (!ReadJsonFile(manifestPath, rootJson)) return false;
        if (!rootJson.is_object() || !rootJson.contains("format") || !rootJson["format"].is_string() ||
            rootJson["format"] != "cucumber.scene" || !rootJson.contains("version") ||
            !rootJson["version"].is_number_integer() || rootJson["version"] != 1)
        {
            std::cerr << "[SceneSerializer] Unsupported or invalid scene package manifest: " << manifestPath << '\n';
            return false;
        }

        std::filesystem::path sceneFile;
        std::filesystem::path levelFile;
        if (!ReadPackageFile(rootJson, "entities", "entities.json", false, sceneFile) ||
            !ReadPackageFile(rootJson, "level", "level.json", false, levelFile))
        {
            return false;
        }

        float lightmapTexelsPerUnit = 1.0f / 8.0f;
        if (rootJson.contains("lightmap_texels_per_unit"))
        {
            const auto& value = rootJson["lightmap_texels_per_unit"];
            if (!value.is_number())
            {
                std::cerr << "[SceneSerializer] Invalid lightmap density in manifest\n";
                return false;
            }
            lightmapTexelsPerUnit = value.get<float>();
            if (!std::isfinite(lightmapTexelsPerUnit) || lightmapTexelsPerUnit <= 0.0f)
            {
                std::cerr << "[SceneSerializer] Invalid lightmap density in manifest\n";
                return false;
            }
        }

        nlohmann::json sceneJson;
        if (!ReadJsonFile(filePath / sceneFile, sceneJson)) return false;
        if (!sceneJson.is_object() || !sceneJson.contains("type") ||
            !sceneJson["type"].is_string() || sceneJson["type"] != "scene")
        {
            std::cerr << "[SceneSerializer] Invalid entities.json in package: " << filePath << '\n';
            return false;
        }

        LevelDocument level;
        std::string error;
        if (!LevelDocumentIO::Load(filePath / levelFile, level, error))
        {
            std::cerr << "[SceneSerializer] Cannot load level.json: " << error << '\n';
            return false;
        }

        std::string levelText;
        if (!LevelDocumentIO::ToString(level, levelText, error))
        {
            std::cerr << "[SceneSerializer] Cannot prepare level document: " << error << '\n';
            return false;
        }
        sceneJson["level"] = nlohmann::json::parse(levelText);
        sceneJson["level_settings"] = {
            { "lightmap_texels_per_unit", lightmapTexelsPerUnit }
        };

        scene->m_filePath = filePath.string();
        scene->m_name = filePath.stem().string();
        return LoadSceneFromMemory(scene, sceneJson);
    }

    if (!ReadJsonFile(filePath, rootJson)) return false;
    if (!rootJson.contains("type") || !rootJson["type"].is_string()) {
        std::cerr << "Неизвестный формат: отсутствует параметр 'type'" << std::endl;
        return false;
    }

    std::string type = rootJson["type"];

    if (type == "scene")
    {
        std::cerr << "[SceneSerializer] Scene files must be opened as package directories: " << filename << '\n';
        return false;
    }

    if (type == "prefab")
    {
        scene->m_type = SceneType::Prefab;
        scene->clear();
        scene->m_filePath = filename;
        scene->m_name = filePath.stem().string();
        
        Entity* prefabRoot = InstantiatePrefab(
            scene, ProjectManager::Get().resolveProjectPath(filename).string(),
            nullptr, UID::Invalid(), false);
        
        if (prefabRoot)
        {
            // Переводим в режим редактирования исходника префаба: снимаем маркеры копии
            std::function<void(Entity*)> clearPrefabFlags = [&](Entity* ent) {
                ent->prefabAssetPath = "";
                ent->isPrefabRoot = false;
                for (auto* child : ent->getChildren()) { clearPrefabFlags(child); }
            };
            
            clearPrefabFlags(prefabRoot);
            scene->awake();
            return true;
        }
        
        return false;
    }

    return false;
}

Entity* SceneSerializer::InstantiatePrefab(WorldScene* scene, const std::string& filename,
                                            Entity* customParent, UID forcedRootUid,
                                            bool initializeComponents)
{
    std::ifstream file(filename);
    if (!file.is_open())
    {
        std::cerr << "[Engine] Не удалось открыть файл префаба: " << filename << std::endl;
        return nullptr;
    }
    
    nlohmann::json prefabJson;
    try
    {
        file >> prefabJson;
    }
    catch (const nlohmann::json::parse_error& e)
    {
        std::cerr << "[Engine] Ошибка парсинга JSON префаба: " << e.what() << std::endl;
        return nullptr;
    }
    
    // Поддерживаем как плоский массив, так и объект с полем "entities"
    nlohmann::json entitiesArray = prefabJson.is_array() ? prefabJson : prefabJson["entities"];
    if (entitiesArray.empty()) return nullptr;
    
    Entity* rootEntityPtr = nullptr;
    
    // ЛИНЕЙНЫЙ ЦИКЛ ЗАГРУЗКИ
    for (const auto& entityJson : entitiesArray)
    {
        std::string name = entityJson.value("name", "Entity");
        auto entity = std::make_unique<Entity>(name);
        entity->scene = scene;
        if (entityJson.contains("local_id") && entityJson["local_id"].is_string())
            entity->prefabLocalId = entityJson["local_id"].get<UID>();
        LoadEntityTags(entityJson, entity.get());
        
        entity->prefabAssetPath = filename;
        
        // Загружаем компоненты.
        if (entityJson.contains("components"))
        {
            DeserializeEntity(entityJson, entity.get());
        }
        Entity* rawEntityPtr = entity.get();
        scene->m_entities.push_back(std::move(entity)); // Передаем владение сцене
        
        // Восстанавливаем родительские связи на лету
        std::string parentPath = entityJson.value("parent", "");
        if (parentPath.empty())
        {
            // Это корень префаба (он идет первым в файле)
            rootEntityPtr = rawEntityPtr;
            rootEntityPtr->isPrefabRoot = true;
            rootEntityPtr->uid = forcedRootUid.isValid() ? forcedRootUid : UID();
        }
        else
        {
            // Поскольку родитель гарантированно был создан на предыдущих итерациях цикла,
            // мы можем безопасно найти его по относительному пути от корня префаба!
            Entity* parent = rootEntityPtr->findEntityByPath(parentPath);
            if (parent) {
                rawEntityPtr->setParent(parent, Entity::ParentTransformPolicy::KeepLocal);
            }
        }
    }
    
    // Если передан внешний родитель сцены
    if (customParent && rootEntityPtr) {
        rootEntityPtr->setParent(customParent, Entity::ParentTransformPolicy::KeepLocal);
    }
    
    // Awake чтобы применить значения из префаба в скриптах
    if (initializeComponents) {
        InitializePrefabComponents(rootEntityPtr);
    }
    
    // Заполнение кэша свойств
    if (rootEntityPtr && prefabJson.contains("exposed_properties"))
    {
        for (const auto& propJson : prefabJson["exposed_properties"])
        {
            ExposedProperty meta;
            meta.load(propJson);
            
            // Разрешаем относительный путь в живой указатель ОДИН раз
            Entity* targetEntity = rootEntityPtr->findEntityByPath(meta.targetNodePath);
            if (targetEntity)
            {
                Component* comp = targetEntity->getComponentByName(meta.componentType);
                if (comp)
                {
                    CachedExposedProperty cachedProp;
                    cachedProp.displayName = meta.displayName;
                    cachedProp.propertyName = meta.propertyName;
                    cachedProp.targetComponent = comp; // Прямая ссылка!
                    
                    rootEntityPtr->m_exposedInterfaceCache.push_back(cachedProp);
                }
            }
        }
    }
    
    return rootEntityPtr;
}

void SceneSerializer::InitializePrefabComponents(Entity* rootEntity)
{
    if (!rootEntity) return;

    std::function<void(Entity*)> initialize = [&](Entity* entity) {
        for (const auto& component : entity->getComponents()) {
            component->awake();
        }
        for (Entity* child : entity->getChildren()) {
            initialize(child);
        }
    };
    initialize(rootEntity);
}

bool SceneSerializer::CreatePrefabFromEntity(WorldScene* scene, Entity* rootEntity, const std::string& savePath)
{
    return SavePrefab(scene, rootEntity, savePath, true);
}

bool SceneSerializer::SavePrefabSource(WorldScene* scene, Entity* rootEntity, const std::string& savePath)
{
    return SavePrefab(scene, rootEntity, savePath, false);
}

bool SceneSerializer::SavePrefab(WorldScene* scene, Entity* rootEntity, const std::string& savePath, bool markAsInstance)
{
    if (!rootEntity) return false;

    std::unordered_set<UID> prefabLocalIds;
    std::function<void(Entity*)> assignLocalIds = [&](Entity* entity) {
        if (!entity->prefabLocalId.isValid() || !prefabLocalIds.insert(entity->prefabLocalId).second)
        {
            if (entity->prefabLocalId.isValid())
                std::cerr << "[SceneSerializer] Duplicate prefab-local ID on entity "
                          << entity->getName() << "; assigning a new one\n";
            do
            {
                entity->prefabLocalId = UID();
            } while (!prefabLocalIds.insert(entity->prefabLocalId).second);
        }

        for (Entity* child : entity->getChildren())
            assignLocalIds(child);
    };
    assignLocalIds(rootEntity);
    
    nlohmann::json prefabJson = nlohmann::json::object();
    prefabJson["type"] = "prefab";
    
    auto exposedProperties = nlohmann::json::array();
    for (const auto& exposed : rootEntity->m_exposedInterfaceCache)
    {
        if (!exposed.targetComponent || !exposed.targetComponent->owner) continue;

        nlohmann::json propertyJson;
        propertyJson["display_name"] = exposed.displayName;
        propertyJson["component_type"] = exposed.targetComponent->getTypeName();
        propertyJson["property_name"] = exposed.propertyName;
        propertyJson["target_path"] = exposed.targetComponent->owner->getPathRelativeTo(rootEntity);
        exposedProperties.push_back(std::move(propertyJson));
    }
    prefabJson["exposed_properties"] = std::move(exposedProperties);
    
    // 2. Собираем плоский список сущностей иерархии
    auto entitiesArray = nlohmann::json::array();
    
    std::function<void(const Entity*)> serializeFlat = [&](const Entity* ent) {
        nlohmann::json entJson;
        entJson["name"] = ent->getName();
        entJson["local_id"] = ent->prefabLocalId;
        if (!ent->getTags().empty()) entJson["tags"] = ent->getTags();
        
        if (ent == rootEntity) {
            entJson["parent"] = ""; // Корень префаба внутри файла не имеет родителя
        } else {
            // Вычисляем путь к родителю относительно корня создаваемого префаба
            entJson["parent"] = ent->getParent()->getPathRelativeTo(rootEntity);
        }
        
        // Записываем ВСЕ компоненты сущности полностью (это эталон класса)
        auto componentsArray = nlohmann::json::array();
        
        if (ent != rootEntity)
        {
            auto comp = ent->getTransformPtr();
            
            nlohmann::json compNode;
            compNode["type"] = comp->getTypeName();
            
            nlohmann::json compData;
            comp->save(compData);
            compNode["data"] = compData;
            
            componentsArray.push_back(compNode);
        }
        
        for (auto& comp : ent->getComponents())
        {
            nlohmann::json compNode;
            compNode["type"] = comp->getTypeName();
            nlohmann::json compData = nlohmann::json::object();
            if (auto* script = dynamic_cast<ScriptComponent*>(comp.get()))
                script->saveForPrefab(compData, rootEntity);
            else
                comp->save(compData);
            compNode["data"] = compData;
            componentsArray.push_back(compNode);
        }
        entJson["components"] = componentsArray;
        
        entitiesArray.push_back(entJson);
        
        // Рекурсивно спускаемся к детям, сохраняя правильный порядок "родитель раньше ребенка"
        for (auto* child : ent->getChildren()) {
            serializeFlat(child);
        }
    };
    
    serializeFlat(rootEntity);
    prefabJson["entities"] = entitiesArray;
    
    // 3. Записываем файл на диск
    std::ofstream file(savePath);
    if (!file.is_open()) {
        std::cerr << "[Engine] Не удалось сохранить файл префаба: " << savePath << std::endl;
        return false;
    }
    file << prefabJson.dump(4);
    file.close();
    if (!file) {
        std::cerr << "[Engine] Не удалось полностью записать файл префаба: " << savePath << std::endl;
        return false;
    }
    
    if (markAsInstance)
    {
        std::function<void(Entity*)> markAsPrefab = [&](Entity* ent) {
            ent->prefabAssetPath = savePath;
            if (ent == rootEntity) {
                ent->isPrefabRoot = true;
                ent->originalPrefabUid = ent->uid;
            } else {
                ent->isPrefabRoot = false;
            }
            for (auto* child : ent->getChildren()) { markAsPrefab(child); }
        };
        markAsPrefab(rootEntity);

        for (const auto& propJson : prefabJson["exposed_properties"])
        {
            CachedExposedProperty cachedProp;
            cachedProp.displayName = propJson["display_name"];
            cachedProp.propertyName = propJson["property_name"];
            cachedProp.targetComponent = &rootEntity->getTransform();
            rootEntity->m_exposedInterfaceCache.push_back(cachedProp);
        }
    }
    
    std::cout << "[SceneSerializer] Префаб успешно создан и привязан к сцене: " << savePath << std::endl;
    return true;
}

bool SceneSerializer::SaveScene(const WorldScene* scene, const std::string& filename)
{
    if (!scene || scene->isPrefabContext()) return false;

    const std::filesystem::path packagePath(filename);
    std::error_code filesystemError;
    std::filesystem::create_directories(packagePath, filesystemError);
    if (filesystemError)
    {
        std::cerr << "[SceneSerializer] Cannot create scene package " << packagePath
                  << ": " << filesystemError.message() << '\n';
        return false;
    }

    nlohmann::json sceneJson;
    if (!SaveSceneToMemory(scene, sceneJson)) {
        std::cerr << "[Engine] Не удалось подготовить данные сцены для сохранения." << std::endl;
        return false;
    }

    nlohmann::json manifest = {
        { "format", "cucumber.scene" },
        { "version", 1 },
        { "entities", "entities.json" },
        { "level", "level.json" },
        { "lightmap", nullptr },
        { "navmesh", nullptr },
        { "editor", "editor.json" }
    };

    const Level* level = scene->getLevel();
    if (!level)
    {
        std::cerr << "[SceneSerializer] A regular scene must own a Level\n";
        return false;
    }
    std::string levelError;
    if (!LevelDocumentIO::Save(packagePath / "level.json", level->document, levelError))
    {
        std::cerr << "[SceneSerializer] Cannot save level.json: " << levelError << '\n';
        return false;
    }
    manifest["lightmap_texels_per_unit"] = level->lightmapTexelsPerUnit;
    if (std::filesystem::exists(packagePath / "lightmap.bin")) manifest["lightmap"] = "lightmap.bin";
    if (std::filesystem::exists(packagePath / "navmesh.bin")) manifest["navmesh"] = "navmesh.bin";

    sceneJson.erase("level");
    sceneJson.erase("level_settings");

    std::ofstream file(packagePath / "entities.json");
    if (!file.is_open()) {
        std::cerr << "[SceneSerializer] Cannot open entities.json for writing in " << packagePath << '\n';
        return false;
    }

    file << sceneJson.dump(4);
    if (!file) {
        std::cerr << "[SceneSerializer] Cannot write entities.json in " << packagePath << '\n';
        return false;
    }
    file.close();

    std::ofstream manifestFile(packagePath / "manifest.json");
    if (!manifestFile.is_open())
    {
        std::cerr << "[SceneSerializer] Cannot open manifest.json for writing in " << packagePath << '\n';
        return false;
    }
    manifestFile << manifest.dump(2);
    if (!manifestFile)
    {
        std::cerr << "[SceneSerializer] Cannot write manifest.json in " << packagePath << '\n';
        return false;
    }

    return true;
}

void SceneSerializer::DeserializeEntity(const nlohmann::json& entityJson, Entity* entity)
{
    auto componentsArray = entityJson.at("components");
    
    for (const auto& compNode : componentsArray)
    {
        std::string compName = compNode.at("type").get<std::string>();
        const nlohmann::json& compData = compNode.at("data");
        
        Component* newComp = nullptr;
        bool componentDataLoaded = false;
        
        // Фабрика компонентов по их текстовому имени
        if (compName == "TransformComponent")
        {
            newComp = &entity->getTransform();
        }
        else if (compName == "MeshComponent")
        {
            newComp = entity->addComponent<MeshComponent>();
            
            std::string path = compData.at("source_glb");
            ModelResource model = ModelLoader::LoadModel((ProjectManager::Get().assetsPath() / path).string());
            
            auto meshComp = static_cast<MeshComponent*>(newComp);
            meshComp->mesh = model.mesh;
            meshComp->materials = model.embeddedMaterials;
        }
        else if (compName == "AnimatorComponent")
        {
            newComp = entity->addComponent<AnimatorComponent>();
            
            std::string path = compData.at("source_glb");
            ModelResource model = ModelLoader::LoadModel((ProjectManager::Get().assetsPath() / path).string());
            
            auto animComp = static_cast<AnimatorComponent*>(newComp);
            animComp->setSkeleton(model.skeleton);
            animComp->m_clips = model.animations;
            animComp->path = path; // HACK
        }
        else if (compName == "AudioComponent")
        {
            newComp = entity->addComponent<AudioComponent>();
            
            std::string path = compData.at("source");
            
            auto audioComp = static_cast<AudioComponent*>(newComp);
            audioComp->init((ProjectManager::Get().assetsPath() / path).string());
        }
        else if (compName == "ScriptComponent")
        {
            newComp = entity->addComponent<ScriptComponent>();
        }
        else if (compName == "CameraComponent")
        {
            newComp = entity->addComponent<CameraComponent>();
        }
        else if (compName == "MovementComponent")
        {
            newComp = entity->addComponent<MovementComponent>();
        }
        else if (compName == "ColliderComponent")
        {
            newComp = entity->addComponent<ColliderComponent>();
        }
        else if (compName == "LightComponent")
        {
            newComp = entity->addComponent<LightComponent>();
        }
        else if (compName == "RigidbodyComponent")
        {
            newComp = entity->addComponent<RigidbodyComponent>();
        }
        
        // Загружаем уникальное состояние
        if (newComp && !componentDataLoaded)
        {
            newComp->load(compData);
        }
    }
}

bool SceneSerializer::SaveSceneToMemory(const WorldScene* scene, nlohmann::json& sceneJson)
{
    sceneJson = nlohmann::json::object();

    auto entitiesArray = nlohmann::json::array();
    
    for (const auto& entity : scene->m_entities)
    {
        // Дочерние объекты префабов пропускаем, они запишутся внутри своего корня в блок overrides
        if (entity->isPrefabChild()) continue;
        
        nlohmann::json entityJson;
        entityJson["uid"] = entity->uid;
        entityJson["name"] = entity->getName();
        if (!entity->getTags().empty() || entity->isPrefabRoot)
            entityJson["tags"] = entity->getTags();
        
        if (entity->getParent()) {
            entityJson["parent"] = entity->getParent()->uid;
        }
        
        if (entity->isPrefabRoot)
        {
            // СЛУЧАЙ 1: Это экземпляр префаба
            entityJson["prefab_path"] =
                ProjectManager::Get().makeProjectRelative(entity->prefabAssetPath);
            
            // ПРИНУДИТЕЛЬНО сохраняем трансформацию именно этого экземпляра на сцене
            auto transformJson = nlohmann::json::object();
            entity->getTransform().save(transformJson);
            entityJson["transform_override"] = transformJson;
            
            nlohmann::json interfaceOverridesJson = nlohmann::json::object();
            
            // Проходим по нашему быстрому кэшу экспортированных свойств
            for (const auto& prop : entity->m_exposedInterfaceCache)
            {
                // Если свойство было изменено на сцене (флаг взведен в ImGui)
                if (entity->isInterfaceOverrideDirty(prop.displayName))
                {
                    if (prop.targetComponent)
                    {
                        // Берем текущее значение и сохраняем его в файл сцены под внешним именем
                        interfaceOverridesJson[prop.displayName] =
                        prop.targetComponent->getExposedValue(prop.propertyName);
                    }
                }
            }
            
            if (!interfaceOverridesJson.empty()) {
                entityJson["interface_overrides"] = interfaceOverridesJson;
            }
        }
        else
        {
            // СЛУЧАЙ 2: Это обычный, уникальный объект сцены
            // Сохраняем все его компоненты полностью
            
            auto componentsArray = nlohmann::json::array();
            
            {
                auto comp = entity->getTransformPtr();
                
                nlohmann::json compNode;
                compNode["type"] = comp->getTypeName();
                
                nlohmann::json compData;
                comp->save(compData);
                compNode["data"] = compData;
                
                componentsArray.push_back(compNode);
            }
            
            for (const auto& comp : entity->getComponents())
            {
                nlohmann::json compNode;
                compNode["type"] = comp->getTypeName();
                
                nlohmann::json compData;
                comp->save(compData);
                compNode["data"] = compData;
                
                componentsArray.push_back(compNode);
            }
            
            entityJson["components"] = componentsArray;
        }
        
        entitiesArray.push_back(entityJson);
    }
    
    sceneJson["entities"] = entitiesArray;
    sceneJson["type"] = "scene";

    if (const Level* level = scene->getLevel())
    {
        std::string levelText;
        std::string error;
        if (!LevelDocumentIO::ToString(level->document, levelText, error))
        {
            std::cerr << "[SceneSerializer] Cannot serialize level snapshot: " << error << '\n';
            return false;
        }
        sceneJson["level"] = nlohmann::json::parse(levelText);
        sceneJson["level_settings"] = {
            { "lightmap_texels_per_unit", level->lightmapTexelsPerUnit }
        };
    }
    
    return true;
}

bool SceneSerializer::LoadSceneFromMemory(WorldScene* scene, const nlohmann::json& sceneJson)
{
    if (!sceneJson.is_object() || !sceneJson.contains("entities") || !sceneJson["entities"].is_array())
    {
        std::cerr << "[SceneSerializer] Invalid in-memory scene data\n";
        return false;
    }

    scene->m_type = SceneType::Level;
    scene->clear();
    
    std::unordered_map<UID, Entity*> entityMap;
    // Мапа для последующего восстановления связей parent-child обычных сущностей
    std::vector<std::pair<Entity*, UID>> nonPrefabParentsToResolve;
    
    // ==========================================
    // ПРОХОД 1: Создание Entity и их компонентов
    // ==========================================
    for (const auto& entityJson : sceneJson["entities"])
    {
        if (entityJson.contains("prefab_path"))
        {
            std::string prefabPath = ProjectManager::Get().resolveProjectPath(
                entityJson["prefab_path"].get<std::string>()).string();
            UID savedRootUid = entityJson["uid"].get<UID>();
            
            // 1. Просто спавним чистую структуру из префаба.
            Entity* prefabRoot = InstantiatePrefab(scene, prefabPath, nullptr, savedRootUid, false);
            
            if (!prefabRoot) continue;
            LoadEntityTags(entityJson, prefabRoot);

            if (entityJson.contains("parent"))
            {
                const UID parentId = entityJson.at("parent").get<UID>();
                if (parentId != 0) {
                    nonPrefabParentsToResolve.push_back({prefabRoot, parentId});
                }
            }
            
            // 2. Если спавн прошел успешно и в сцене сохранены уникальные трансформации
            if (prefabRoot && entityJson.contains("transform_override"))
            {
                // Перезаписываем дефолтный трансформ сценовыми данными
                prefabRoot->getTransformPtr()->load(entityJson["transform_override"]);
            }
            
            // Читаем метаданные префаба, чтобы знать его интерфейс (таблицу экспорта)
            nlohmann::json prefabFileJson;
            std::ifstream pFile(prefabPath);
            pFile >> prefabFileJson;
            
            std::vector<ExposedProperty> exposedInterface;
            if (prefabFileJson.contains("exposed_properties"))
            {
                for (const auto& propJson : prefabFileJson["exposed_properties"])
                {
                    ExposedProperty prop;
                    prop.load(propJson);
                    exposedInterface.push_back(prop);
                }
            }
            
            // 3. Накатываем оверрайды интерфейса из файла сцены
            if (entityJson.contains("interface_overrides"))
            {
                const auto& sceneOverrides = entityJson["interface_overrides"];
                
                for (const auto& prop : exposedInterface)
                {
                    // Если сцена переопределила это внешнее свойство
                    if (sceneOverrides.contains(prop.displayName))
                    {
                        nlohmann::json newValue = sceneOverrides[prop.displayName];
                        
                        // Находим целевую сущность внутри префаба по её NodePath!
                        Entity* targetEntity = prefabRoot->findEntityByPath(prop.targetNodePath);
                        if (targetEntity)
                        {
                            // Находим нужный компонент на этой сущности
                            Component* comp = targetEntity->getComponentByName(prop.componentType);
                            if (comp)
                            {
                                // Записываем значение напрямую во внутренность префаба!
                                comp->setExposedValue(prop.propertyName, newValue);
                            }
                        }
                    }
                }
            }
        }
        else
        {
            std::string name = entityJson.value("name", "Unnamed_Entity");
//            std::cout << "Load " << name << std::endl;
            
            auto entity = std::make_unique<Entity>(name);
            entity->uid = entityJson.at("uid").get<UID>();
            entity->scene = scene;
            LoadEntityTags(entityJson, entity.get());
            
            if (entityJson.contains("parent"))
            {
                UID parentId = entityJson.at("parent").get<UID>();
                
                if (parentId != 0) {
                    nonPrefabParentsToResolve.push_back({entity.get(), parentId});
                }
            }
            
            if (entityJson.contains("components"))
            {
                DeserializeEntity(entityJson, entity.get());
            }
            
            entityMap[entity->uid] = entity.get();
            scene->m_entities.push_back(std::move(entity));
        }
    }
    
    // Восстанавливаем parent-child связи для ОБЫЧНЫХ сущностей сцены
    for (auto& [child, parentUID] : nonPrefabParentsToResolve)
    {
        Entity* parent = scene->findEntityByUID(parentUID);
        if (parent && child) child->setParent(parent, Entity::ParentTransformPolicy::KeepLocal);
    }

    if (sceneJson.contains("level"))
    {
        LevelDocument document;
        std::string error;
        if (!sceneJson["level"].is_object() ||
            !LevelDocumentIO::FromString(sceneJson["level"].dump(), document, error))
        {
            std::cerr << "[SceneSerializer] Cannot deserialize level document: " << error << '\n';
            return false;
        }

        float lightmapTexelsPerUnit = 1.0f / 8.0f;
        if (sceneJson.contains("level_settings") &&
            sceneJson["level_settings"].is_object() &&
            sceneJson["level_settings"].contains("lightmap_texels_per_unit"))
        {
            const auto& value = sceneJson["level_settings"]["lightmap_texels_per_unit"];
            if (!value.is_number())
            {
                std::cerr << "[SceneSerializer] Invalid lightmap density in scene data\n";
                return false;
            }
            lightmapTexelsPerUnit = value.get<float>();
            if (!std::isfinite(lightmapTexelsPerUnit) || lightmapTexelsPerUnit <= 0.0f)
            {
                std::cerr << "[SceneSerializer] Invalid lightmap density in scene data\n";
                return false;
            }
        }

        Level& level = scene->ensureLevel();
        level.document = std::move(document);
        level.lightmapTexelsPerUnit = lightmapTexelsPerUnit;
        if (!level.rebuildFromDocument()) return false;
    }
    
    // ВСЕ сущности созданы, ВСЕ parent-child связи восстановлены.
    // Теперь безопасно вызываем awake() для абсолютно всех компонентов на сцене:
    for (auto& entity : scene->m_entities)
    {
        entity->awake();
    }
    
    return true;
}
