#include "AngelScriptBindings.h"

#include "renderer/DecalManager.h"
#include "renderer/ParticleSystem.h"
#include "renderer/SpriteRenderer.h"

#include <angelscript.h>
#include <glm/glm.hpp>

static void AddBillboardShort(int textureId, glm::vec3 position, float scale, float zRot)
{
    SpriteRenderer::AddBillboard(textureId, position, scale, zRot);
}

void RegisterSpriteRenderer(asIScriptEngine* engine)
{
    engine->SetDefaultNamespace("SpriteRenderer");
    engine->RegisterGlobalFunction("int PreloadTexture(const string &in)", asFUNCTION(SpriteRenderer::PreloadProjectTexture), asCALL_CDECL);
    engine->RegisterGlobalFunction("void AddBillboard(int, Vector3, float, float)", asFUNCTION(AddBillboardShort), asCALL_CDECL);
    engine->SetDefaultNamespace("");

    engine->SetDefaultNamespace("ParticleSystem");
    engine->RegisterGlobalFunction("void SpawnSparks(const Vector3 &in position, const Vector3 &in normal, int count)",
                                   asFUNCTION(ParticleSystem::SpawnSparks),
                                   asCALL_CDECL);
    
    engine->RegisterGlobalFunction("void SpawnBlood(const Vector3 &in position, const Vector3 &in normal, int count)",
                                   asFUNCTION(ParticleSystem::SpawnBlood), asCALL_CDECL);
    
    engine->RegisterGlobalFunction("void SpawnDust(const Vector3 &in position, int count)",
                                   asFUNCTION(ParticleSystem::SpawnDust), asCALL_CDECL);
    
    engine->RegisterGlobalFunction("void SpawnSmoke(const Vector3 &in position, int count)",
                                   asFUNCTION(ParticleSystem::SpawnSmoke), asCALL_CDECL);
    
    engine->RegisterGlobalFunction("void SpawnTracer(const Vector3 &in start, const Vector3 &in end)",
                                   asFUNCTION(ParticleSystem::SpawnTracer), asCALL_CDECL);
    engine->SetDefaultNamespace("");

    engine->SetDefaultNamespace("DecalManager");
    engine->RegisterGlobalFunction("void AddDecal(int textureId, Vector3 position, Vector3 normal, float size, float lifespan)",
                                   asFUNCTION(DecalManager::AddDecal), asCALL_CDECL);
    engine->SetDefaultNamespace("");
}

