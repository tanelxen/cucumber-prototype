//
//  PhysicsCommon.h
//  Cucumber
//
//  Created by Fedor Artemenkov on 22.09.26.
//

#pragma once

#include <Jolt/Jolt.h>
#include <Jolt/Physics/PhysicsSystem.h>
#include <Jolt/Physics/Collision/ObjectLayer.h>
#include <Jolt/Physics/Collision/BroadPhase/BroadPhaseLayer.h>

#include <glm/glm.hpp>

class Entity;
class Component;

// One Quake unit is one inch.
inline constexpr float QUAKE_UNITS_TO_METERS = 0.0254f;

inline JPH::Vec3 QuakeToJolt(const glm::vec3& value)
{
    return JPH::Vec3(value.x * QUAKE_UNITS_TO_METERS,
                     value.y * QUAKE_UNITS_TO_METERS,
                     value.z * QUAKE_UNITS_TO_METERS);
}

inline JPH::RVec3 QuakeToJoltPosition(const glm::vec3& value)
{
    return JPH::RVec3(value.x * QUAKE_UNITS_TO_METERS,
                      value.y * QUAKE_UNITS_TO_METERS,
                      value.z * QUAKE_UNITS_TO_METERS);
}

inline glm::vec3 JoltToQuake(const JPH::Vec3& value)
{
    constexpr float METERS_TO_QUAKE_UNITS = 1.0f / QUAKE_UNITS_TO_METERS;
    return glm::vec3(value.GetX(), value.GetY(), value.GetZ()) * METERS_TO_QUAKE_UNITS;
}

inline glm::vec3 JoltToQuakePosition(const JPH::RVec3& value)
{
    constexpr float METERS_TO_QUAKE_UNITS = 1.0f / QUAKE_UNITS_TO_METERS;
    return glm::vec3(static_cast<float>(value.GetX()),
                     static_cast<float>(value.GetY()),
                     static_cast<float>(value.GetZ())) * METERS_TO_QUAKE_UNITS;
}

struct PhysicsUserData {
    Entity* entity = nullptr;
    Component* component = nullptr;
};

struct RaycastHit
{
    bool bHit = false;             // Было ли попадание?
    float fraction = 1.0f;         // Доля пути луча (от 0.0 до 1.0)
    glm::vec3 hitPosition{0.0f};   // Точка пересечения в мировых координатах движка
    glm::vec3 hitNormal{0.0f};     // Нормаль поверхности в точке попадания
    Entity* hitEntity = nullptr;   // Сущность, в которую попали
    Component* hitComponent = nullptr; // Компонент коллизии, если попали в динамику
};

namespace Layers {
    static constexpr JPH::ObjectLayer STATIC                = 0; // Статика мира
    static constexpr JPH::ObjectLayer CHARACTER_MOVEMENT    = 1; // Для ExtendedUpdate
    static constexpr JPH::ObjectLayer CHARACTER_HITBOX      = 2; // Для mInnerBodyLayer
    static constexpr JPH::ObjectLayer INTERACTIVE           = 3; // Двери, платформы, разрушаемые ящики
    static constexpr JPH::ObjectLayer PROJECTILE            = 4; // Физические снаряды (ракеты, гранаты, плазма)
    static constexpr JPH::ObjectLayer TRIGGER               = 5; // Аптечки, зоны урона, триггеры скриптов
    static constexpr JPH::ObjectLayer DEBRIS                = 6; // осколки ящиков, гильзы, рэгдоллы
    static constexpr JPH::ObjectLayer NUM_LAYERS            = 7;
}

namespace LayerBits {
    constexpr uint32_t ToBit(JPH::ObjectLayer layer) { return 1u << layer; }
    
    static constexpr uint32_t STATIC                = ToBit(Layers::STATIC);
    static constexpr uint32_t CHARACTER_MOVEMENT    = ToBit(Layers::CHARACTER_MOVEMENT);
    static constexpr uint32_t CHARACTER_HITBOX      = ToBit(Layers::CHARACTER_HITBOX);
    static constexpr uint32_t INTERACTIVE           = ToBit(Layers::INTERACTIVE);
    static constexpr uint32_t PROJECTILE            = ToBit(Layers::PROJECTILE);
    static constexpr uint32_t TRIGGER               = ToBit(Layers::TRIGGER);
    static constexpr uint32_t DEBRIS                = ToBit(Layers::DEBRIS);
    static constexpr uint32_t ALL                   = 0xFFFFFFFF;
}

namespace BroadPhaseLayers {
    static constexpr JPH::BroadPhaseLayer NON_MOVING(0);
    static constexpr JPH::BroadPhaseLayer MOVING(1);
    static constexpr uint32_t NUM_LAYERS = 2;
}

class BPLayerInterfaceImpl final : public JPH::BroadPhaseLayerInterface {
public:
    BPLayerInterfaceImpl() {
        mObjectToBroadPhase[Layers::STATIC]                 = BroadPhaseLayers::NON_MOVING;
        mObjectToBroadPhase[Layers::CHARACTER_MOVEMENT]     = BroadPhaseLayers::MOVING;
        mObjectToBroadPhase[Layers::CHARACTER_HITBOX]       = BroadPhaseLayers::MOVING;
        mObjectToBroadPhase[Layers::INTERACTIVE]            = BroadPhaseLayers::MOVING;
        mObjectToBroadPhase[Layers::PROJECTILE]             = BroadPhaseLayers::MOVING;
        mObjectToBroadPhase[Layers::TRIGGER]                = BroadPhaseLayers::MOVING;
        mObjectToBroadPhase[Layers::DEBRIS]                 = BroadPhaseLayers::MOVING;
    }
    
    uint32_t GetNumBroadPhaseLayers() const override { return BroadPhaseLayers::NUM_LAYERS; }
    JPH::BroadPhaseLayer GetBroadPhaseLayer(JPH::ObjectLayer inLayer) const override { return mObjectToBroadPhase[inLayer]; }
    
#if defined(JPH_EXTERNAL_PROFILE) || defined(JPH_PROFILE_ENABLED)
    const char* GetBroadPhaseLayerName(JPH::BroadPhaseLayer inLayer) const override {
        if (inLayer == BroadPhaseLayers::NON_MOVING) return "NON_MOVING";
        if (inLayer == BroadPhaseLayers::MOVING)     return "MOVING";
        return "INVALID";
    }
#endif
    
private:
    JPH::BroadPhaseLayer mObjectToBroadPhase[Layers::NUM_LAYERS];
};

// Фильтр: какие слои могут сталкиваться друг с другом
class ObjectLayerPairFilterImpl final : public JPH::ObjectLayerPairFilter
{
public:
    bool ShouldCollide(JPH::ObjectLayer inLayer1, JPH::ObjectLayer inLayer2) const override
    {
        switch (inLayer1)
        {
            case Layers::STATIC:
                return inLayer2 == Layers::CHARACTER_MOVEMENT || inLayer2 == Layers::INTERACTIVE || inLayer2 == Layers::PROJECTILE || inLayer2 == Layers::DEBRIS;
                
            case Layers::CHARACTER_MOVEMENT:
                return inLayer2 == Layers::STATIC || inLayer2 == Layers::INTERACTIVE || inLayer2 == Layers::CHARACTER_HITBOX || inLayer2 == Layers::TRIGGER;
                
            case Layers::CHARACTER_HITBOX:
                return inLayer2 == Layers::TRIGGER || inLayer2 == Layers::PROJECTILE;
                
            case Layers::INTERACTIVE:
                return inLayer2 == Layers::STATIC || inLayer2 == Layers::INTERACTIVE || inLayer2 == Layers::PROJECTILE || inLayer2 == Layers::DEBRIS;
                
            case Layers::PROJECTILE:
                return inLayer2 == Layers::STATIC || inLayer2 == Layers::CHARACTER_HITBOX || inLayer2 == Layers::INTERACTIVE;
                
            case Layers::TRIGGER:
                return inLayer2 == Layers::CHARACTER_MOVEMENT;
                
            case Layers::DEBRIS:
                return inLayer2 == Layers::STATIC || inLayer2 == Layers::INTERACTIVE;
                
            default:
                return false;
        }
    }
};

class ObjectVsBroadPhaseLayerFilterImpl final : public JPH::ObjectVsBroadPhaseLayerFilter {
public:
    bool ShouldCollide(JPH::ObjectLayer inLayer1, JPH::BroadPhaseLayer inLayer2) const override {
        switch (inLayer1) {
            case Layers::STATIC:
                // Статика проверяется только против движущихся объектов (никогда против другой статики)
                return inLayer2 == BroadPhaseLayers::MOVING;
                
            case Layers::CHARACTER_HITBOX:
            case Layers::TRIGGER:
                // Хитбоксам персонажей и триггерам не нужно проверяться со статической картой в BroadPhase
                return inLayer2 == BroadPhaseLayers::MOVING;
                
            case Layers::CHARACTER_MOVEMENT:
            case Layers::INTERACTIVE:
            case Layers::PROJECTILE:
            case Layers::DEBRIS:
                // Всем остальным нужно видеть и статический пол (NON_MOVING), и платформы/объекты (MOVING)
                return true;
                
            default:
                return false;
        }
    }
};
