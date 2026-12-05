//
//  PhysicsSystem.cpp
//  Cucumber
//
//  Created by Fedor Artemenkov on 17.10.26.
//

#include "PhysicsSystem.h"
#include "PhysicsContactListener.h"

#include <Jolt/RegisterTypes.h>
#include <Jolt/Core/Factory.h>

#include <Jolt/Core/TempAllocator.h>

#include <Jolt/Physics/PhysicsSystem.h>

PhysicsSystem::PhysicsSystem() = default;

PhysicsSystem::~PhysicsSystem()
{
    Shutdown();
}

void PhysicsSystem::Init()
{
    JPH::RegisterDefaultAllocator();
    JPH::Factory::sInstance = new JPH::Factory();
    JPH::RegisterTypes();
    
    m_TempAllocator = new JPH::TempAllocatorImpl(10 * 1024 * 1024);
    
    m_JobSystem = new JPH::JobSystemThreadPool(JPH::cMaxPhysicsJobs,
                                               JPH::cMaxPhysicsBarriers,
                                               static_cast<int>(std::thread::hardware_concurrency()) - 1);
    
    // Jolt works in meters; convert Quake-scale tolerances at the physics boundary.
    JPH::PhysicsSettings settings;
    
    settings.mTimeBeforeSleep = 0.5f;
    settings.mPointVelocitySleepThreshold = 2.0f * QUAKE_UNITS_TO_METERS;
    
    settings.mPenetrationSlop = 0.5f * QUAKE_UNITS_TO_METERS;
    
    // Инициализируем систему базовыми параметрами
    m_physicsSystem.Init(1024, 0, 1024, 1024,
                         m_bpInterface,
                         m_objVsBpFilter,
                         m_objPairFilter);
    
    // Применяем настройки сна и погрешностей к физическому миру
    m_physicsSystem.SetPhysicsSettings(settings);
    
    m_physicsSystem.SetGravity(QuakeToJolt(glm::vec3(0.0f, -800.0f, 0.0f)));
    
    m_contactListener = std::make_unique<PhysicsContactListener>();
    m_physicsSystem.SetContactListener(m_contactListener.get());
}

void PhysicsSystem::Shutdown()
{
    if (m_JobSystem)
    {
        delete m_JobSystem;
        m_JobSystem = nullptr;
    }
    
    if (m_TempAllocator)
    {
        delete m_TempAllocator;
        m_TempAllocator = nullptr;
    }
    
    // Удаляем фабрику при выходе из движка
    if (JPH::Factory::sInstance)
    {
        delete JPH::Factory::sInstance;
        JPH::Factory::sInstance = nullptr;
    }
}

void PhysicsSystem::Update(float dt)
{
    if (m_TempAllocator && m_JobSystem)
    {
        m_physicsSystem.Update(dt, 1, m_TempAllocator, m_JobSystem);
    }
}

#include <Jolt/Physics/Collision/RayCast.h>
#include <Jolt/Physics/Collision/CastResult.h>
#include <Jolt/Physics/Collision/CollisionCollectorImpl.h>
#include <Jolt/Physics/Body/BodyLockInterface.h>

// БЫСТРЫЙ ФИЛЬТР ПО СЛОЯМ (работает на этапе BroadPhase без BodyLock)
class MaskObjectLayerFilter final : public JPH::ObjectLayerFilter
{
public:
    explicit MaskObjectLayerFilter(uint32_t mask) : mMask(mask) {}
    
    bool ShouldCollide(JPH::ObjectLayer inLayer) const override
    {
        return (mMask & LayerBits::ToBit(inLayer)) != 0;
    }
private:
    uint32_t mMask;
};

// ФИЛЬТР ПО СУЩНОСТИ (вызывается только для тел из разрешенных слоев)
class IgnoreEntityBodyFilter final : public JPH::BodyFilter
{
public:
    explicit IgnoreEntityBodyFilter(const Entity* ignoreEntity) : mIgnoreEntity(ignoreEntity) {}
    
    bool ShouldCollide(const JPH::BodyID& inBodyID) const override
    {
        if (!mIgnoreEntity)
            return true;
        
        // Используем NoLock версию или стандартный Lock (в Jolt GetUserData безопасен без лока, если тела не удаляются в этот момент)
        uint64_t rawUserData = PhysicsSystem::Get().GetJolt().GetBodyInterfaceNoLock().GetUserData(inBodyID);
        if (rawUserData != 0)
        {
            auto* userData = reinterpret_cast<const PhysicsUserData*>(rawUserData);
            if (userData && userData->entity == mIgnoreEntity)
                return false;
        }
        return true;
    }
private:
    const Entity* mIgnoreEntity;
};

void PhysicsSystem::lineTrace(struct RaycastHit& outHit,
                              const glm::vec3& start,
                              const glm::vec3& direction,
                              float maxDistance,
                              Entity* ignoreEntity,
                              uint32_t mask) const
{
    glm::vec3 normDir = glm::normalize(direction);
    
    outHit.bHit = false;
    outHit.fraction = 1.0f;
    outHit.hitPosition = start + normDir * maxDistance;
    outHit.hitNormal = -normDir;
    outHit.hitEntity = nullptr;
    outHit.hitComponent = nullptr;
    
    glm::vec3 rayVector = normDir * maxDistance;
    JPH::RRayCast joltRay(QuakeToJoltPosition(start), QuakeToJolt(rayVector));
    
    JPH::ClosestHitCollisionCollector<JPH::CastRayCollector> collector;
    JPH::RayCastSettings raySettings;
    
    MaskObjectLayerFilter layerFilter(mask);
    IgnoreEntityBodyFilter bodyFilter(ignoreEntity);
    
    PhysicsSystem::Get().GetJolt().GetNarrowPhaseQuery().CastRay(joltRay,
                                                                 raySettings,
                                                                 collector,
                                                                 JPH::BroadPhaseLayerFilter(),
                                                                 layerFilter,
                                                                 bodyFilter);
    
    if (collector.HadHit())
    {
        outHit.fraction = collector.mHit.mFraction;
        outHit.bHit = true;
        outHit.hitPosition = start + normDir * (maxDistance * outHit.fraction);
        
        JPH::BodyLockRead lock(PhysicsSystem::Get().GetJolt().GetBodyLockInterface(), collector.mHit.mBodyID);
        if (lock.Succeeded())
        {
            const JPH::Body& body = lock.GetBody();
            
            JPH::Vec3 joltNormal = body.GetWorldSpaceSurfaceNormal(collector.mHit.mSubShapeID2, joltRay.GetPointOnRay(outHit.fraction));
            outHit.hitNormal = glm::vec3(joltNormal.GetX(), joltNormal.GetY(), joltNormal.GetZ());
            
            if (body.GetUserData() != 0)
            {
                auto* userData = reinterpret_cast<const PhysicsUserData*>(body.GetUserData());
                if (userData)
                {
                    outHit.hitEntity = userData->entity;
                    outHit.hitComponent = userData->component;
                }
            }
        }
    }
}
