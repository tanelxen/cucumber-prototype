//
//  ColliderComponent.cpp
//  Cucumber
//
//  Created by Fedor Artemenkov on 28.09.26.
//

#include "ColliderComponent.h"
#include "RigidbodyComponent.h"
#include "scene/Entity.h"
#include "physics/PhysicsSystem.h"
#include "renderer/GizmoRender.h"

#include <Jolt/Physics/Collision/Shape/BoxShape.h>
#include <Jolt/Physics/Collision/Shape/SphereShape.h>
#include <Jolt/Physics/Collision/Shape/CapsuleShape.h>
#include <Jolt/Physics/Collision/Shape/RotatedTranslatedShape.h>
#include <Jolt/Physics/Body/BodyCreationSettings.h>

void ColliderComponent::save(nlohmann::json& j) const
{
    j["centerOffset"] = { centerOffset.x, centerOffset.y, centerOffset.z };
    
    switch (shapeType)
    {
        case ColliderShapeType::Box:
            j["shapeType"] = "box";
            j["boxHalfExtents"] = { boxHalfExtents.x, boxHalfExtents.y, boxHalfExtents.z };
            break;
            
        case ColliderShapeType::Sphere:
            j["shapeType"] = "sphere";
            j["sphereRadius"] = sphereRadius;
            break;
            
        case ColliderShapeType::Capsule:
            j["shapeType"] = "capsule";
            j["capsuleRadius"] = capsuleRadius;
            j["capsuleHalfHeight"] = capsuleHalfHeight;
            break;
    }
    
    j["sensor"] = isTrigger;
}

void ColliderComponent::load(const nlohmann::json& j)
{
    if(j.contains("centerOffset"))
    {
        auto vector = j.at("centerOffset").get<std::vector<float>>();
        centerOffset = glm::vec3(vector[0], vector[1], vector[2]);
    }
    
    if(j.contains("shapeType"))
    {
        std::string str = j.at("shapeType");
        
        if (str == "box") shapeType = ColliderShapeType::Box;
        else if (str == "sphere") shapeType = ColliderShapeType::Sphere;
        else if (str == "capsule") shapeType = ColliderShapeType::Capsule;
    }
    
    if(j.contains("boxHalfExtents"))
    {
        auto vector = j.at("boxHalfExtents").get<std::vector<float>>();
        boxHalfExtents = glm::vec3(vector[0], vector[1], vector[2]);
    }
    
    if(j.contains("sphereRadius"))
    {
        sphereRadius = j.at("sphereRadius").get<float>();
    }
    
    if(j.contains("capsuleRadius"))
    {
        capsuleRadius = j.at("capsuleRadius").get<float>();
    }
    
    if(j.contains("capsuleHalfHeight"))
    {
        capsuleHalfHeight = j.at("capsuleHalfHeight").get<float>();
    }
    
    if(j.contains("sensor"))
    {
        isTrigger = j.at("sensor").get<bool>();
    }
}

ColliderComponent::~ColliderComponent()
{
    DestroyStaticBody();
}

JPH::ShapeRefC ColliderComponent::GetOrCreateShape()
{
    JPH::ShapeSettings::ShapeResult result;
    
    switch (shapeType)
    {
        case ColliderShapeType::Box:
        {
            JPH::BoxShapeSettings settings(QuakeToJolt(boxHalfExtents));
            result = settings.Create();
            break;
        }
        case ColliderShapeType::Sphere:
        {
            JPH::SphereShapeSettings settings(sphereRadius * QUAKE_UNITS_TO_METERS);
            result = settings.Create();
            break;
        }
        case ColliderShapeType::Capsule:
        {
            JPH::CapsuleShapeSettings settings(capsuleHalfHeight * QUAKE_UNITS_TO_METERS,
                                               capsuleRadius * QUAKE_UNITS_TO_METERS);
            result = settings.Create();
            break;
        }
    }
    
    if (result.HasError())
    {
        // Логируем ошибку создания формы (например, если размер <= 0)
        return nullptr;
    }
    
    JPH::ShapeRefC baseShape = result.Get();
    
    // Если задано смещение центра формы (например, пивот в ногах), оборачиваем в RotatedTranslatedShape
    if (glm::length(centerOffset) > 0.001f)
    {
        JPH::RotatedTranslatedShapeSettings offsetSettings(
                                                           QuakeToJolt(centerOffset),
                                                           JPH::Quat::sIdentity(),
                                                           baseShape
                                                           );
        auto offsetResult = offsetSettings.Create();
        if (!offsetResult.HasError())
        {
            return offsetResult.Get();
        }
    }
    
    return baseShape;
}

void ColliderComponent::start()
{
    // Если на сущности есть RigidbodyComponent, он сам заберет нашу форму и создаст тело!
    if (owner->getComponent<RigidbodyComponent>())
    {
        return;
    }
    
    // Иначе работаем как неподвижный Static Collider (стена или статичный триггер)
    JPH::ShapeRefC shape = GetOrCreateShape();
    if (!shape) return;
    
    auto& bodyInterface = PhysicsSystem::Get().GetBodyInterface();
    glm::vec3 worldPos = owner->getTransform().getWorldPosition() + centerOffset;
    glm::quat worldRot = owner->getTransform().getWorldRotation();
    
    JPH::BodyCreationSettings settings(shape,
                                       QuakeToJoltPosition(worldPos),
                                       JPH::Quat(worldRot.x, worldRot.y, worldRot.z, worldRot.w),
                                       JPH::EMotionType::Static,
                                       isTrigger ? Layers::TRIGGER : layer);
    
    if (isTrigger)
    {
        settings.mIsSensor = true;
        settings.mCollideKinematicVsNonDynamic = true; // Чтобы срабатывал на CharacterVirtual
    }
    
    JPH::Body* body = bodyInterface.CreateBody(settings);
    
    if (body)
    {
        m_staticBodyID = body->GetID();
        m_userData.entity = owner;
        m_userData.component = this;
        body->SetUserData(reinterpret_cast<JPH::uint64>(&m_userData));
        
        bodyInterface.AddBody(m_staticBodyID, JPH::EActivation::DontActivate);
    }
}

void ColliderComponent::DestroyStaticBody()
{
    if (!m_staticBodyID.IsInvalid())
    {
        auto& bodyInterface = PhysicsSystem::Get().GetBodyInterface();
        bodyInterface.RemoveBody(m_staticBodyID);
        bodyInterface.DestroyBody(m_staticBodyID);
        m_staticBodyID = JPH::BodyID();
    }
}

void ColliderComponent::gizmo()
{
    const glm::vec3 pos = owner->getTransform().getWorldPosition() + centerOffset;
    const glm::vec4 col = isTrigger ? glm::vec4{ 1, 0, 1, 1 } : glm::vec4{ 1, 1, 0, 1 };
    GizmoRender::Get().DrawAABB(pos - boxHalfExtents, pos + boxHalfExtents, col);
}
