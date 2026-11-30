#include "AngelScriptBindings.h"

#include "physics/PhysicsCommon.h"
#include "scene/Entity.h"
#include "scene/SceneManager.h"

#include <angelscript.h>
#include <glm/glm.hpp>

#include <cassert>
#include <cstdint>

namespace {
    struct RaycastResult
    {
        glm::vec3 point;
        glm::vec3 normal;
        Entity* entity;
    };
    
    bool MakeRaycast(const glm::vec3& start, const glm::vec3& dir, float distance, RaycastResult& hit, Entity* ignore)
    {
        auto activeScene = SceneManager::Get().getActiveScene();
        if (!activeScene) return false;
        
        RaycastHit result;
        uint32_t mask = LayerBits::STATIC | LayerBits::INTERACTIVE | LayerBits::CHARACTER_HITBOX;
        activeScene->lineTrace(result, start, dir, distance, ignore, mask);
        
        hit.point = result.hitPosition;
        hit.normal = result.hitNormal;
        hit.entity = result.hitEntity;
        
        return result.bHit;
    }
}

void RegisterPhysics(asIScriptEngine* engine)
{
    int r;
    
    // 1. Регистрируем тип RaycastResult
    r = engine->RegisterObjectType("RaycastResult", sizeof(RaycastResult),
                                   asOBJ_VALUE | asOBJ_POD | asOBJ_APP_CLASS_C | asOBJ_APP_CLASS_ALLFLOATS); assert(r >= 0);
    
    // 2. Регистрируем свойства
    r = engine->RegisterObjectProperty("RaycastResult", "Vector3 point", asOFFSET(RaycastResult, point)); assert(r >= 0);
    r = engine->RegisterObjectProperty("RaycastResult", "Vector3 normal", asOFFSET(RaycastResult, normal)); assert(r >= 0);
    r = engine->RegisterObjectProperty("RaycastResult", "Entity@ entity", asOFFSET(RaycastResult, entity)); assert(r >= 0);
    
    engine->SetDefaultNamespace("Physics");
    engine->RegisterGlobalFunction("bool Raycast(const Vector3 &in start, const Vector3 &in dir, float distance, RaycastResult &out hit, Entity &in ignore)",
                                   asFUNCTION(MakeRaycast), asCALL_CDECL);
    engine->SetDefaultNamespace("");
}

