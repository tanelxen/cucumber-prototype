#include "AngelScriptBindings.h"

#include "scene/Entity.h"
#include "scene/World.h"

#include <angelscript.h>
#include <scriptarray/scriptarray.h>

#include <string>
#include <vector>

namespace
{
    CScriptArray* CreateEntityArray(asIScriptGeneric* gen, const std::vector<Entity*>& entities)
    {
        asITypeInfo* arrayType = gen->GetEngine()->GetTypeInfoByDecl("array<Entity@>");
        if (!arrayType)
        {
            asGetActiveContext()->SetException("AngelScript array<Entity@> type is unavailable");
            return nullptr;
        }

        CScriptArray* result = CScriptArray::Create(arrayType, static_cast<asUINT>(entities.size()));
        if (!result)
        {
            asGetActiveContext()->SetException("Failed to allocate entity result array");
            return nullptr;
        }

        for (size_t i = 0; i < entities.size(); ++i)
        {
            Entity* entity = entities[i];
            result->SetValue(static_cast<asUINT>(i), &entity);
        }
        return result;
    }

    std::vector<std::string> ReadStringArray(CScriptArray* array)
    {
        std::vector<std::string> strings;
        if (!array) return strings;

        strings.reserve(array->GetSize());
        for (asUINT i = 0; i < array->GetSize(); ++i)
            strings.push_back(*static_cast<std::string*>(array->At(i)));
        return strings;
    }

    void Scene_FindEntitiesWithTag(asIScriptGeneric* gen)
    {
        auto* scene = static_cast<WorldScene*>(gen->GetObject());
        const auto& tag = *static_cast<std::string*>(gen->GetArgObject(0));
        auto* result = CreateEntityArray(
            gen, scene ? scene->findEntitiesWithTag(tag) : std::vector<Entity*>{});
        if (result) gen->SetReturnAddress(result);
    }

    void Scene_FindEntitiesWithAnyTag(asIScriptGeneric* gen)
    {
        auto* scene = static_cast<WorldScene*>(gen->GetObject());
        auto* tags = static_cast<CScriptArray*>(gen->GetArgObject(0));
        auto* result = CreateEntityArray(
            gen, scene ? scene->findEntitiesWithAnyTag(ReadStringArray(tags)) : std::vector<Entity*>{});
        if (result) gen->SetReturnAddress(result);
    }

    void Scene_FindEntitiesWithAllTags(asIScriptGeneric* gen)
    {
        auto* scene = static_cast<WorldScene*>(gen->GetObject());
        auto* tags = static_cast<CScriptArray*>(gen->GetArgObject(0));
        auto* result = CreateEntityArray(
            gen, scene ? scene->findEntitiesWithAllTags(ReadStringArray(tags)) : std::vector<Entity*>{});
        if (result) gen->SetReturnAddress(result);
    }

    void Scene_FindFirstEntityWithAnyTag(asIScriptGeneric* gen)
    {
        auto* scene = static_cast<WorldScene*>(gen->GetObject());
        auto* tags = static_cast<CScriptArray*>(gen->GetArgObject(0));
        Entity* result = scene ? scene->findFirstEntityWithAnyTag(ReadStringArray(tags)) : nullptr;
        gen->SetReturnAddress(result);
    }

    void Scene_FindFirstEntityWithAllTags(asIScriptGeneric* gen)
    {
        auto* scene = static_cast<WorldScene*>(gen->GetObject());
        auto* tags = static_cast<CScriptArray*>(gen->GetArgObject(0));
        Entity* result = scene ? scene->findFirstEntityWithAllTags(ReadStringArray(tags)) : nullptr;
        gen->SetReturnAddress(result);
    }
}

void RegisterScene(asIScriptEngine* engine)
{
    engine->RegisterObjectType("Scene", 0, asOBJ_REF | asOBJ_NOCOUNT);
    engine->RegisterObjectMethod("Scene", "array<Entity@>@ FindEntitiesWithTag(const string &in) const",
                                 asFUNCTION(Scene_FindEntitiesWithTag), asCALL_GENERIC);
    engine->RegisterObjectMethod("Scene", "array<Entity@>@ FindEntitiesWithAnyTag(const array<string> &in) const",
                                 asFUNCTION(Scene_FindEntitiesWithAnyTag), asCALL_GENERIC);
    engine->RegisterObjectMethod("Scene", "array<Entity@>@ FindEntitiesWithAllTags(const array<string> &in) const",
                                 asFUNCTION(Scene_FindEntitiesWithAllTags), asCALL_GENERIC);
    engine->RegisterObjectMethod("Scene", "Entity@ FindEntityWithTag(const string &in) const",
                                 asMETHOD(WorldScene, findFirstEntityWithTag), asCALL_THISCALL);
    engine->RegisterObjectMethod("Scene", "Entity@ FindEntityWithAnyTag(const array<string> &in) const",
                                 asFUNCTION(Scene_FindFirstEntityWithAnyTag), asCALL_GENERIC);
    engine->RegisterObjectMethod("Scene", "Entity@ FindEntityWithAllTags(const array<string> &in) const",
                                 asFUNCTION(Scene_FindFirstEntityWithAllTags), asCALL_GENERIC);
}

