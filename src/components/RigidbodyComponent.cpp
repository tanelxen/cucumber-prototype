//
//  RigidbodyComponent.cpp
//  Cucumber
//
//  Created by Fedor Artemenkov on 18.10.26.
//

#include "RigidbodyComponent.h"
#include "ColliderComponent.h"
#include "scene/Entity.h"
#include "physics/PhysicsSystem.h"
#include <Jolt/Physics/Body/BodyCreationSettings.h>

RigidbodyComponent::~RigidbodyComponent()
{
    DestroyPhysicsBody();
}

void RigidbodyComponent::start()
{
    CreatePhysicsBody();
}

void RigidbodyComponent::CreatePhysicsBody()
{
    // 1. Ищем ColliderComponent на этой же сущности
    auto* collider = owner->getComponent<ColliderComponent>();
    if (!collider)
    {
        // Без коллайдера твердое тело не создать (можно вывести предупреждение в консоль)
        return;
    }
    
    JPH::ShapeRefC shape = collider->GetOrCreateShape();
    if (!shape) return;
    
    auto& bodyInterface = PhysicsSystem::Get().GetBodyInterface();
    glm::vec3 worldPos = owner->getTransform().getWorldPosition();
    glm::quat worldRot = owner->getTransform().getWorldRotation();
    
    JPH::EMotionType joltMotion = (bodyType == PhysicsBodyType::Dynamic)
    ? JPH::EMotionType::Dynamic
    : JPH::EMotionType::Kinematic;
    
    // Если на коллайдере стоит галочка isTrigger, тело становится триггером (если слой не переопределен, например, под PROJECTILE)
    JPH::ObjectLayer finalLayer = (collider->isTrigger && collider->layer != Layers::PROJECTILE)
    ? Layers::TRIGGER
    : collider->layer;
    
    JPH::BodyCreationSettings settings(shape,
                                       QuakeToJoltPosition(worldPos),
                                       JPH::Quat(worldRot.x, worldRot.y, worldRot.z, worldRot.w),
                                       joltMotion,
                                       finalLayer
                                       );
    
    if (collider->isTrigger)
    {
        settings.mIsSensor = true;
        settings.mCollideKinematicVsNonDynamic = true;
    }
    
    if (bodyType == PhysicsBodyType::Dynamic)
    {
        settings.mOverrideMassProperties = JPH::EOverrideMassProperties::CalculateMassAndInertia;
        settings.mMassPropertiesOverride.mMass = mass;
        settings.mGravityFactor = gravityFactor;
    }
    
    settings.mFriction = friction;
    settings.mRestitution = restitution;
    
    JPH::Body* body = bodyInterface.CreateBody(settings);
    if (body)
    {
        m_bodyID = body->GetID();
        
        // Сохраняем указатель на ColliderComponent в userData, чтобы при срабатывании триггера
        // PhysicsContactListener мог вызвать collider->CallTriggerEnter(...)!
        m_userData.entity = owner;
        m_userData.component = collider;
        body->SetUserData(reinterpret_cast<JPH::uint64>(&m_userData));
        
        bodyInterface.AddBody(m_bodyID, JPH::EActivation::Activate);
    }
}

void RigidbodyComponent::DestroyPhysicsBody()
{
    if (!m_bodyID.IsInvalid())
    {
        auto& bodyInterface = PhysicsSystem::Get().GetBodyInterface();
        bodyInterface.RemoveBody(m_bodyID);
        bodyInterface.DestroyBody(m_bodyID);
        m_bodyID = JPH::BodyID();
    }
}

void RigidbodyComponent::SyncTransformToPhysics(float dt)
{
    if (m_bodyID.IsInvalid() || bodyType != PhysicsBodyType::Kinematic) return;
    
    auto& bodyInterface = PhysicsSystem::Get().GetBodyInterface();
    glm::vec3 worldPos = owner->getTransform().getWorldPosition();
    glm::quat worldRot = owner->getTransform().getWorldRotation();
    
    // MoveKinematic автоматически рассчитывает скорость платформы, чтобы игрок не соскальзывал!
    bodyInterface.MoveKinematic(m_bodyID,
                                QuakeToJoltPosition(worldPos),
                                JPH::Quat(worldRot.x, worldRot.y, worldRot.z, worldRot.w),
                                dt
                                );
}

void RigidbodyComponent::SyncPhysicsToTransform()
{
    if (m_bodyID.IsInvalid() || bodyType != PhysicsBodyType::Dynamic) return;
    
    auto& bodyInterface = PhysicsSystem::Get().GetBodyInterface();
    if (!bodyInterface.IsActive(m_bodyID)) return; // Спящие тела не трогаем
    
    JPH::RVec3 pos = bodyInterface.GetPosition(m_bodyID);
    JPH::Quat rot = bodyInterface.GetRotation(m_bodyID);
    
    // Передаем координаты обратно в трансформ сущности движка
    owner->getTransform().setPosition(JoltToQuakePosition(pos));
    owner->getTransform().setRotation(glm::quat(rot.GetW(), rot.GetX(), rot.GetY(), rot.GetZ()));
}

void RigidbodyComponent::addImpulse(const glm::vec3& force, const glm::vec3& point)
{
    JPH::BodyInterface& bodyInterface = PhysicsSystem::Get().GetJolt().GetBodyInterface();
    
    if (m_bodyID.IsInvalid() || bodyType != PhysicsBodyType::Dynamic) return;

    bodyInterface.ActivateBody(m_bodyID);
    bodyInterface.AddImpulse(m_bodyID, QuakeToJolt(force), QuakeToJoltPosition(point));
}

void RigidbodyComponent::save(nlohmann::json& j) const
{
    j["restitution"] = restitution;
    j["friction"] = friction;
    j["mass"] = mass;
    
    j["gravityFactor"] = gravityFactor;
    
    switch (bodyType)
    {
        case PhysicsBodyType::Dynamic:
            j["bodyType"] = "dynamic";
            break;
            
        case PhysicsBodyType::Kinematic:
            j["bodyType"] = "kinematic";
            break;
    }
}

void RigidbodyComponent::load(const nlohmann::json& j)
{
    if(j.contains("restitution"))
    {
        restitution = j.at("restitution").get<float>();
    }
    
    if(j.contains("friction"))
    {
        friction = j.at("friction").get<float>();
    }
    
    if(j.contains("mass"))
    {
        mass = j.at("mass").get<float>();
    }
    
    if(j.contains("gravityFactor"))
    {
        gravityFactor = j.at("gravityFactor").get<float>();
    }
    
    if(j.contains("bodyType"))
    {
        std::string str = j.at("bodyType");
        
        if (str == "dynamic") bodyType = PhysicsBodyType::Dynamic;
        else if (str == "kinematic") bodyType = PhysicsBodyType::Kinematic;
    }
}
