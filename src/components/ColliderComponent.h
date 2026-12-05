//
//  ColliderComponent.h
//  Cucumber
//
//  Created by Fedor Artemenkov on 28.09.26.
//

#include "Component.h"
#include "physics/PhysicsCommon.h"
#include <glm/glm.hpp>
#include <Jolt/Jolt.h>
#include <Jolt/Physics/Body/BodyID.h>
#include <Jolt/Physics/Collision/Shape/Shape.h>

enum class ColliderShapeType {
    Box,
    Sphere,
    Capsule
};

class PhysicsContactListener;

struct ColliderComponent : public Component
{
    ~ColliderComponent();
    
    const std::string getTypeName() const override { return "ColliderComponent"; }
    
    void start() override;
    void gizmo() override;
    void save(nlohmann::json& j) const override;
    void load(const nlohmann::json& j) override;
    
    // Настройки формы
    ColliderShapeType shapeType = ColliderShapeType::Box;
    glm::vec3 centerOffset = { 0.0f, 0.0f, 0.0f }; // Смещение центра относительно Transform
    
    glm::vec3 boxHalfExtents = { 16.0f, 16.0f, 16.0f }; // Для Box
    float sphereRadius = 16.0f;                         // Для Sphere
    float capsuleRadius = 16.0f;                        // Для Capsule
    float capsuleHalfHeight = 32.0f;                    // Для Capsule (половина высоты цилиндрической части)
    
    // Физические параметры
    JPH::ObjectLayer layer = Layers::INTERACTIVE;
    bool isTrigger = false;
    
    // Коллбэки для триггеров
    std::function<void(Entity*)> onTriggerEnter;
    std::function<void(Entity*)> onTriggerExit;
    
    // Создает и кэширует форму Jolt (может вызываться со стороны RigidbodyComponent)
    JPH::ShapeRefC GetOrCreateShape();
    
    // Используется ТОЛЬКО если на сущности нет RigidbodyComponent (Static Collider)
    JPH::BodyID m_staticBodyID;
    PhysicsUserData m_userData;
    
    void DestroyStaticBody();
    
private:
    void CallTriggerEnter(Entity* other) { if (onTriggerEnter) onTriggerEnter(other); }
    void CallTriggerExit(Entity* other)  { if (onTriggerExit)  onTriggerExit(other);  }
    friend PhysicsContactListener;
};
