//
//  RigidbodyComponent.hpp
//  Cucumber
//
//  Created by Fedor Artemenkov on 18.10.26.
//

#pragma once

#include "Component.h"
#include "physics/PhysicsCommon.h"
#include <glm/glm.hpp>
#include <Jolt/Jolt.h>
#include <Jolt/Physics/Body/BodyID.h>

enum class PhysicsBodyType {
    Dynamic,   // Падающие ящики, гранаты, осколки (DEBRIS)
    Kinematic  // Двери, платформы, летящие ракеты, движущиеся триггеры
};

struct RigidbodyComponent : public Component
{
    ~RigidbodyComponent();
    
    const std::string getTypeName() const override { return "RigidbodyComponent"; }
    
    void start() override;
    void save(nlohmann::json& j) const override;
    void load(const nlohmann::json& j) override;
    
    // Физические настройки (форма берется из ColliderComponent!)
    PhysicsBodyType bodyType = PhysicsBodyType::Dynamic;
    float mass = 1.0f;
    float friction = 0.5f;
    float restitution = 0.2f;
    float gravityFactor = 1.0f; // Можно поставить 0.0f для летящей ракеты!
    
    void addImpulse(const glm::vec3& force, const glm::vec3& point);
    void setLinearVelocity(const glm::vec3& velocity);
    
    // Синхронизация трансформов
    void SyncTransformToPhysics(float dt); // Для Kinematic (двигаем платформу или ракету скриптом)
    void SyncPhysicsToTransform();         // Для Dynamic (физика двигает ящик или гранату)
    
    JPH::BodyID m_bodyID;
    PhysicsUserData m_userData;
    
    void CreatePhysicsBody();
    void DestroyPhysicsBody();
};

