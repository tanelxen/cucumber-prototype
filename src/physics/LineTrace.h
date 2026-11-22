//
//  LineTrace.h
//  Cucumber
//
//  Created by Fedor Artemenkov on 22.09.26.
//

#pragma once

#include <Jolt/Physics/Collision/RayCast.h>
#include <Jolt/Physics/Collision/CastResult.h>
#include <Jolt/Physics/Collision/CollisionCollectorImpl.h>
#include <Jolt/Physics/Body/BodyLockInterface.h>

void WorldScene::lineTrace(struct RaycastHit& outHit,
                           const glm::vec3& start,
                           const glm::vec3& direction,
                           float maxDistance,
                           Entity* ignoreEntity,
                           uint32_t mask) const
{
    outHit.bHit = false;
    outHit.fraction = 1.0f;
    outHit.hitPosition = start + direction * maxDistance;
    outHit.hitNormal = -direction;
    outHit.hitEntity = nullptr;
    outHit.hitComponent = nullptr;
    
    glm::vec3 normDir = glm::normalize(direction);
    glm::vec3 rayVector = normDir * maxDistance;
    JPH::RRayCast joltRay(QuakeToJoltPosition(start), QuakeToJolt(rayVector));
    
    JPH::ClosestHitCollisionCollector<JPH::CastRayCollector> collector;
    JPH::RayCastSettings raySettings;
    
    // УЛУЧШЕННЫЙ ФИЛЬТР ЛУЧА
    class CucumberBodyFilter : public JPH::BodyFilter
    {
    public:
        uint32_t mMask;
        const Entity* mIgnoreEntity;
        
        CucumberBodyFilter(uint32_t mask, const Entity* ignoreEntity)
        : mMask(mask), mIgnoreEntity(ignoreEntity) {}
        
        bool ShouldCollide(const JPH::BodyID& inBodyID) const override
        {
            JPH::BodyLockRead lock(PhysicsSystem::Get().GetJolt().GetBodyLockInterface(), inBodyID);
            
            if (lock.Succeeded())
            {
                const JPH::Body& body = lock.GetBody();
                
                // 1. СРАЗУ ИГНОРИРУЕМ СТРЕЛКА (или указанную сущность) по UserData
                if (mIgnoreEntity && body.GetUserData() != 0)
                {
                    auto* userData = reinterpret_cast<const PhysicsUserData*>(body.GetUserData());
                    if (userData && userData->entity == mIgnoreEntity)
                    {
                        return false; // Луч пролетит насквозь
                    }
                }
                
                // 2. Проверяем битовую маску слоев
                uint32_t bodyLayerBit = Layers::ToCollisionLayerBit(body.GetObjectLayer());
                return (mMask & bodyLayerBit) != 0;
            }
            
            return false;
        }
    };
    
    // Передаем mask и ignoreEntity в конструктор фильтра
    CucumberBodyFilter filter(mask, ignoreEntity);
    
    PhysicsSystem::Get().GetJolt().GetNarrowPhaseQuery().CastRay(joltRay,
                                                                 raySettings,
                                                                 collector,
                                                                 JPH::BroadPhaseLayerFilter(),
                                                                 JPH::ObjectLayerFilter(),
                                                                 filter);
    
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
                auto* userData = reinterpret_cast<PhysicsUserData*>(body.GetUserData());
                if (userData)
                {
                    outHit.hitEntity = userData->entity;
                    outHit.hitComponent = userData->component;
                }
            }
        }
    }
}
