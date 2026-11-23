//
//  SourceMapScene.cpp
//  TryOpenGL
//
//  Created by Fedor Artemenkov on 12.05.25.
//

#include "Entity.h"

#define GLM_ENABLE_EXPERIMENTAL
#include <glm/gtx/matrix_decompose.hpp>

#include <iostream>
#include <unordered_set>

#include "components/RigidbodyComponent.h"

//#define radians(deg) ((deg) * (M_PI / 180.0f))

Entity::Entity(const std::string& name) : m_name(std::move(name))
{
    m_transform.owner = this;
}

Entity::~Entity()
{
}

bool Entity::hasTag(const std::string& tag) const
{
    return std::find(m_tags.begin(), m_tags.end(), tag) != m_tags.end();
}

void Entity::addTag(const std::string& tag)
{
    if (!tag.empty() && !hasTag(tag))
        m_tags.push_back(tag);
}

void Entity::removeTag(const std::string& tag)
{
    m_tags.erase(std::remove(m_tags.begin(), m_tags.end(), tag), m_tags.end());
}

void Entity::setTags(const std::vector<std::string>& tags)
{
    m_tags.clear();
    for (const std::string& tag : tags)
        addTag(tag);
}

void Entity::addImpulse(const glm::vec3& force, const glm::vec3& point)
{
    if(auto body = getComponent<RigidbodyComponent>())
    {
        body->addImpulse(force, point);
    }
}

void Entity::destroyComponent(Component* component)
{
    if (!component || component->isPendingKill) return;

    if (!scene) {
        std::cerr << "[Entity] Cannot destroy a component without an owning scene." << std::endl;
        return;
    }
    
    component->isPendingKill = true;
    component->enabled = false; // Сразу выключаем, чтобы он не апдейтился в этом кадре
    
    // Передаем Сцене задачу физически удалить его в конце кадра
    scene->queueComponentDestruction(component);
    
    // Удаляем из мапы быстрого поиска GetComponents
    auto range = m_componentMap.equal_range(typeid(*component));
    for (auto it = range.first; it != range.second; ++it) {
        if (it->second == component) {
            m_componentMap.erase(it);
            break;
        }
    }
}

void Entity::awake()
{
    for (auto& component : m_components)
    {
        component->awake();
    }
}

void Entity::freeComponentMemory(Component* component)
{
    // 1. Удаляем из мапы быстрого поиска GetComponents
    auto range = m_componentMap.equal_range(typeid(*component));
    for (auto it = range.first; it != range.second; ++it) {
        if (it->second == component) {
            m_componentMap.erase(it);
            break;
        }
    }
    
    // 2. Освобождаем unique_ptr из вектора
    m_components.erase(std::remove_if(m_components.begin(), m_components.end(),
                                      [component](const auto& comp) { return comp.get() == component; }),
                       m_components.end()
                       );
}

void Entity::destroy(ChildDestructionPolicy childPolicy)
{
    if (m_isPendingKill) return;

    if (!scene) {
        std::cerr << "[Entity] Cannot destroy an entity without an owning scene." << std::endl;
        return;
    }

    Entity* survivingParent = parent;
    while (survivingParent && survivingParent->m_isPendingKill)
        survivingParent = survivingParent->parent;

    if (parent) {
        auto& siblings = parent->children;
        siblings.erase(std::remove(siblings.begin(), siblings.end(), this), siblings.end());
        parent = nullptr;
    }

    m_isPendingKill = true;
    
    for (auto& component : m_components) {
        destroyComponent(component.get());
    }
    
    const bool destroyChildren =
        childPolicy == ChildDestructionPolicy::Destroy || isPrefabRoot;
    while (!children.empty())
    {
        Entity* child = children.back();
        if (child) {
            if (destroyChildren)
                child->destroy(ChildDestructionPolicy::Destroy);
            else
                child->setParent(survivingParent, true);
        } else {
            children.pop_back();
        }
    }
    
    // Ставим саму сущность в очередь Сцены на удаление в конце кадра
    scene->queueEntityDestruction(this);
}

void Entity::setParent(Entity* newParent, bool keepRelative)
{
    if (newParent == this ||
        (newParent && (newParent->m_isPendingKill || newParent->scene != scene))) {
        return;
    }

    if (parent == newParent) {
        return;
    }

    std::unordered_set<Entity*> visited;
    for (Entity* ancestor = newParent; ancestor; ancestor = ancestor->parent) {
        if (ancestor == this || !visited.insert(ancestor).second) {
            return;
        }
    }

    // 1. Запоминаем текущую МИРОВУЮ матрицу объекта, пока старая иерархия еще активна
    glm::mat4 oldWorldMatrix = m_transform.getWorldMatrix();
    
    // 2. Если у объекта уже был родитель, удаляем себя из его списка детей
    if (parent) {
        auto& pChildren = parent->children;
        pChildren.erase(std::remove(pChildren.begin(), pChildren.end(), this), pChildren.end());
    }
    
    parent = newParent;
    
    // 3. Добавляем себя новому родителю
    if (parent) {
        parent->children.push_back(this);
    }
    
    if (keepRelative)
    {
        // 4. ПЕРЕСЧЕТ ЛОКАЛЬНЫХ КООРДИНАТ
        if (parent)
        {
            // Получаем инвертированную мировую матрицу НОВОГО родителя
            glm::mat4 inverseParentMatrix = glm::inverse(parent->getTransform().getWorldMatrix());
            
            // Вычисляем новую локальную матрицу объекта относительно нового родителя
            glm::mat4 newLocalMatrix = inverseParentMatrix * oldWorldMatrix;
            
            // Раскладываем локальную матрицу на компоненты: position, rotation, scale
            glm::vec3 newLocalPos;
            glm::quat newLocalRot;
            glm::vec3 newLocalScale;
            glm::vec3 skew;                  // Временная переменная (не используется)
            glm::vec4 perspective;           // Временная переменная (не используется)
            
            glm::decompose(newLocalMatrix, newLocalScale, newLocalRot, newLocalPos, skew, perspective);
            
            // Применяем новые локальные трансформации
            // (Используем внутренние методы, которые не вызывают invalidateTransform повторно,
            // либо обновляем напрямую приватные поля Transform, если у GameObject есть к ним доступ)
            m_transform.setLocalPositionRaw(newLocalPos);
            m_transform.setLocalRotationRaw(newLocalRot);
            m_transform.setLocalScaleRaw(newLocalScale);
        }
        else
        {
            // Если объект вынесли в корень сцены, его локальные координаты становятся мировыми
            glm::vec3 newLocalPos;
            glm::quat newLocalRot;
            glm::vec3 newLocalScale;
            glm::vec3 skew;
            glm::vec4 perspective;
            
            glm::decompose(oldWorldMatrix, newLocalScale, newLocalRot, newLocalPos, skew, perspective);
            
            m_transform.setLocalPositionRaw(newLocalPos);
            m_transform.setLocalRotationRaw(newLocalRot);
            m_transform.setLocalScaleRaw(newLocalScale);
        }
    }
    
    // При смене родителя мировая матрица объекта (и его детей) гарантированно изменится
    invalidateTransform();
}

void Entity::invalidateTransform()
{
    auto& transform = getTransform();
    
    if (transform.isDirty()) return;
    transform.setDirty();
    
    // Быстро и без переборов всей сцены идем по указателям к детям
    for (Entity* child : children)
    {
        child->invalidateTransform();
    }
}

nlohmann::json Entity::serializeToSnapshot() const
{
    nlohmann::json json;
    json["name"] = m_name;
    json["tags"] = m_tags;
    
    auto componentsArray = nlohmann::json::array();
    
    {
        auto comp = getTransformPtr();
        
        nlohmann::json compNode;
        compNode["type"] = comp->getTypeName();
        
        nlohmann::json compData;
        comp->save(compData);
        compNode["data"] = compData;
        
        componentsArray.push_back(compNode);
    }
    
    for (auto& comp : m_components)
    {
        nlohmann::json compJson;
        compJson["type"] = comp->getTypeName();
        
        nlohmann::json compData;
        comp->save(compData);
        compJson["data"] = compData;
        
        componentsArray.push_back(compJson);
    }
    json["components"] = componentsArray;
    return json;
}

#include <sstream>

Entity* Entity::findEntityByPath(const std::string& path) const
{
    if (path.empty() || path == ".") {
        return const_cast<Entity*>(this);
    }
    
    std::vector<std::string> tokens;
    std::stringstream ss(path);
    std::string token;
    
    // Разбиваем путь по разделителю '/'
    while (std::getline(ss, token, '/')) {
        if (!token.empty()) {
            tokens.push_back(token);
        }
    }
    
    Entity* current = const_cast<Entity*>(this);
    
    for (const std::string& nodeName : tokens) {
        if (!current) return nullptr;
        
        if (nodeName == "..") {
            // Поднимаемся к родителю
            current = current->getParent();
        } else {
            // Ищем среди прямых детей по имени
            Entity* foundChild = nullptr;
            for (auto* child : current->getChildren()) {
                if (child->getName() == nodeName) {
                    foundChild = child;
                    break;
                }
            }
            current = foundChild; // Спускаемся на уровень ниже
        }
    }
    
    return current;
}

Entity* Entity::findEntityByPrefabLocalId(const UID& localId) const
{
    if (!localId.isValid()) return nullptr;
    if (prefabLocalId == localId) return const_cast<Entity*>(this);

    for (Entity* child : children)
    {
        if (Entity* found = child->findEntityByPrefabLocalId(localId))
            return found;
    }
    return nullptr;
}

std::string Entity::getPathRelativeTo(const Entity* root) const
{
    if (this == root) return ".";

    std::vector<const Entity*> rootAncestors;
    for (const Entity* current = root; current; current = current->parent)
        rootAncestors.push_back(current);

    const Entity* commonAncestor = this;
    while (commonAncestor &&
           std::find(rootAncestors.begin(), rootAncestors.end(), commonAncestor) == rootAncestors.end())
    {
        commonAncestor = commonAncestor->parent;
    }

    if (!commonAncestor) return {};

    std::vector<std::string> pathParts;
    for (const Entity* current = this; current != commonAncestor; current = current->parent)
        pathParts.push_back(current->m_name);

    size_t parentSteps = 0;
    for (const Entity* current = root; current != commonAncestor; current = current->parent)
        ++parentSteps;

    std::string result;
    for (size_t i = 0; i < parentSteps; ++i)
    {
        if (!result.empty()) result += "/";
        result += "..";
    }
    for (auto it = pathParts.rbegin(); it != pathParts.rend(); ++it)
    {
        if (!result.empty()) result += "/";
        result += *it;
    }

    return result.empty() ? "." : result;
}
