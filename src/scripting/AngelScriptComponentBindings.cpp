#include "AngelScriptBindings.h"
#include "AngelScriptRuntime.h"

#include "audio/AudioSystem.h"
#include "components/AnimatorComponent.h"
#include "components/AudioComponent.h"
#include "components/ColliderComponent.h"
#include "components/LightComponent.h"
#include "components/MovementComponent.h"
#include "components/TransformComponent.h"
#include "scene/Entity.h"

#include <angelscript.h>
#include <glm/glm.hpp>

#include <cassert>
#include <iostream>
#include <memory>
#include <string>
// #include <utility>

namespace
{
class ScriptCallback
{
public:
    explicit ScriptCallback(asIScriptFunction* callback)
    {
        if (callback && callback->GetFuncType() == asFUNC_DELEGATE)
        {
            asIScriptFunction* function = callback->GetDelegateFunction();
            void* object = callback->GetDelegateObject();
            asITypeInfo* objectType = callback->GetDelegateObjectType();
            if (function && object && objectType)
            {
                callback->GetEngine()->AddRefScriptObject(object, objectType);
                function->AddRef();
                m_function = function;
                m_object = object;
                m_objectType = objectType;
                callback->Release();
                return;
            }
        }

        m_function = callback;
    }

    ~ScriptCallback()
    {
        asIScriptEngine* engine = m_function ? m_function->GetEngine() : nullptr;
        if (m_function)
            m_function->Release();
        if (m_object && engine)
            engine->ReleaseScriptObject(m_object, m_objectType);
    }

    explicit operator bool() const { return m_function != nullptr; }
    asIScriptEngine* getEngine() const { return m_function->GetEngine(); }

    int prepare(asIScriptContext* context) const
    {
        const int result = context->Prepare(m_function);
        if (result >= 0 && m_object)
            context->SetObject(m_object);
        return result;
    }

private:
    asIScriptFunction* m_function = nullptr;
    void* m_object = nullptr;
    asITypeInfo* m_objectType = nullptr;
};

template <typename SetArguments>
void InvokeScriptCallback(const std::shared_ptr<ScriptCallback>& callback,
                          const char* description, SetArguments setArguments)
{
    asIScriptEngine* engine = callback->getEngine();
    asIScriptContext* context = asGetActiveContext();
    const bool isNested = context != nullptr;
    if (!context) context = engine->RequestContext();
    if (!context)
    {
        std::cerr << "[AngelScript] Failed to acquire a context for " << description << std::endl;
        return;
    }

    if (callback->prepare(context) < 0)
    {
        std::cerr << "[AngelScript] Failed to prepare " << description << std::endl;
        if (!isNested) engine->ReturnContext(context);
        return;
    }

    setArguments(context);
    if (context->Execute() != asEXECUTION_FINISHED)
        std::cerr << "[AngelScript] Failed to execute " << description << std::endl;
    if (!isNested) engine->ReturnContext(context);
}
}

void RegisterTransformComponent(asIScriptEngine* engine)
{
    int r;
    
    // Регистрируем TransformComponent. asOBJ_REF | asOBJ_NOCOUNT означает,
    // что AngelScript не управляет временем жизни этого C++ объекта (вы им управляете сами)
    r = engine->RegisterObjectType("TransformComponent", 0, asOBJ_REF | asOBJ_NOCOUNT); assert(r >= 0);
    
    // Регистрируем позицию как свойство "position"
    r = engine->RegisterObjectMethod("TransformComponent", "Vector3 GetPosition() const", asMETHOD(TransformComponent, getPosition), asCALL_THISCALL); assert(r >= 0);
    r = engine->RegisterObjectMethod("TransformComponent", "void SetPosition(const Vector3 &in)", asMETHOD(TransformComponent, setPosition), asCALL_THISCALL); assert(r >= 0);
    
    r = engine->RegisterObjectMethod("TransformComponent", "Vector3 GetWorldPosition() const",
                                     asMETHOD(TransformComponent, getWorldPosition), asCALL_THISCALL); assert(r >= 0);
    
    // Скрываем кватернион! Регистрируем углы Эйлера как свойство "rotation"
    r = engine->RegisterObjectMethod("TransformComponent", "Vector3 GetRotation() const", asMETHOD(TransformComponent, getRotation), asCALL_THISCALL); assert(r >= 0);
    
    r = engine->RegisterObjectMethod("TransformComponent", "void SetRotation(const Vector3 &in)",
                                     asMETHODPR(TransformComponent, setRotation, (const glm::vec3&), void),
                                     asCALL_THISCALL);
    
    // FIXME: Сеттеры и геттеры (set_position и get_position) срабатывают некорректно для цепочек вида transform.position += velocity * dt;
    
    r = engine->RegisterObjectMethod("TransformComponent", "Vector3 GetForward()", asMETHOD(TransformComponent, getForward), asCALL_THISCALL); assert(r >= 0);
    r = engine->RegisterObjectMethod("TransformComponent", "Vector3 GetRight()", asMETHOD(TransformComponent, getRight), asCALL_THISCALL); assert(r >= 0);
    
    
    r = engine->RegisterObjectMethod("TransformComponent", "void Rotate(const Vector3 &in)", asMETHOD(TransformComponent, rotate), asCALL_THISCALL); assert(r >= 0);
    r = engine->RegisterObjectMethod("TransformComponent", "void RotatePitch(float)", asMETHOD(TransformComponent, rotatePitch), asCALL_THISCALL); assert(r >= 0);
    r = engine->RegisterObjectMethod("TransformComponent", "void RotateYaw(float)", asMETHOD(TransformComponent, rotateYaw), asCALL_THISCALL); assert(r >= 0);
    r = engine->RegisterObjectMethod("TransformComponent", "void RotateRoll(float)", asMETHOD(TransformComponent, rotateRoll), asCALL_THISCALL); assert(r >= 0);
    
    r = engine->RegisterObjectMethod("TransformComponent", "void Translate(const Vector3 &in)", asMETHOD(TransformComponent, translate), asCALL_THISCALL); assert(r >= 0);
    r = engine->RegisterObjectMethod("TransformComponent", "void TranslateX(float)", asMETHOD(TransformComponent, translateX), asCALL_THISCALL); assert(r >= 0);
    r = engine->RegisterObjectMethod("TransformComponent", "void TranslateY(float)", asMETHOD(TransformComponent, translateY), asCALL_THISCALL); assert(r >= 0);
    r = engine->RegisterObjectMethod("TransformComponent", "void TranslateZ(float)", asMETHOD(TransformComponent, translateZ), asCALL_THISCALL); assert(r >= 0);
}

static void PlaySound(const std::string& path)
{
    AudioSystem::Get().PlaySound(path);
}

void RegisterAudioComponent(asIScriptEngine* engine)
{
    // Регистрируем Entity как тип-ссылку (без подсчета ссылок)
    engine->RegisterObjectType("AudioComponent", 0, asOBJ_REF | asOBJ_NOCOUNT);
    
    // Регистрируем метод получения AudioComponent у Entity
    engine->RegisterObjectMethod("AudioComponent", "void Play()", asMETHOD(AudioComponent, play), asCALL_THISCALL);
    
    engine->RegisterGlobalFunction("void PlaySound(const string &in)", asFUNCTION(PlaySound), asCALL_CDECL);
}

void RegisterLightComponent(asIScriptEngine *engine)
{
    engine->RegisterObjectType("LightComponent", 0, asOBJ_REF | asOBJ_NOCOUNT);
    engine->RegisterObjectProperty("LightComponent", "float intensity", asOFFSET(LightComponent, intensity));
}

static void AddAnimatorNotify(AnimatorComponent* animator, const std::string& clipName,
                              float time, asIScriptFunction* callback)
{
    auto callbackRef = std::make_shared<ScriptCallback>(callback);
    if (!animator || !*callbackRef) return;

    animator->addNotify(clipName, time, [callbackRef] {
        InvokeScriptCallback(callbackRef, "animation notify", [](asIScriptContext*) {});
    });
}

static void SetOnClipFinishedCallback(AnimatorComponent* animator,
                                      asIScriptFunction* callback)
{
    auto callbackRef = std::make_shared<ScriptCallback>(callback);
    if (!animator) return;
    if (!*callbackRef)
    {
        animator->setOnClipFinishedCallback({});
        return;
    }

    animator->setOnClipFinishedCallback([callbackRef](const std::string& clipName) {
        std::string name = clipName;
        InvokeScriptCallback(callbackRef, "clip-finished callback", [&](asIScriptContext* context) {
            context->SetArgAddress(0, &name);
        });
    });
}

static void SetOnAnimEventCallback(AnimatorComponent* animator,
                                  asIScriptFunction* callback)
{
    auto callbackRef = std::make_shared<ScriptCallback>(callback);
    if (!animator) return;
    if (!*callbackRef)
    {
        animator->setOnAnimEvent({});
        return;
    }

    animator->setOnAnimEvent([callbackRef](const std::string& eventName,
                                           const std::string& eventParam) {
        std::string name = eventName;
        std::string param = eventParam;
        InvokeScriptCallback(callbackRef, "animation event callback", [&](asIScriptContext* context) {
            context->SetArgObject(0, &name);
            context->SetArgObject(1, &param);
        });
    });
}

void RegisterAnimatorComponent(asIScriptEngine* engine)
{
    // Регистрируем Entity как тип-ссылку (без подсчета ссылок)
    engine->RegisterObjectType("AnimatorComponent", 0, asOBJ_REF | asOBJ_NOCOUNT);
    
    // Регистрация методов очереди
    engine->RegisterObjectMethod("AnimatorComponent", "void Play(const string &in, bool, float = 0.0f)",
                                 asMETHODPR(AnimatorComponent, play, (const std::string&, bool, float), void), asCALL_THISCALL);
    
    engine->RegisterObjectMethod("AnimatorComponent", "void PlayQueue(const string &in, const string &in, bool, float = 0.2f)",
                                 asMETHODPR(AnimatorComponent, playQueue, (const std::string&, const std::string&, bool, float), void), asCALL_THISCALL);
    
    
    // Для Варианта А (коллбэки): регистрируем сигнатуру функции-делегата в AngelScript
    engine->RegisterFuncdef("void OnClipFinishedCallback(const string &in)");
    engine->RegisterObjectMethod("AnimatorComponent",
                                 "void set_onClipFinished(OnClipFinishedCallback@) property",
                                 asFUNCTION(SetOnClipFinishedCallback), asCALL_CDECL_OBJFIRST);
    
    engine->RegisterFuncdef("void OnAnimEventCallback(const string &in eventName, const string &in eventParam)");
    engine->RegisterObjectMethod("AnimatorComponent",
                                 "void set_onAnimEvent(OnAnimEventCallback@) property",
                                 asFUNCTION(SetOnAnimEventCallback), asCALL_CDECL_OBJFIRST);
    
    // Сигнатура функции, которая выполнится в момент нотифая
    engine->RegisterFuncdef("void OnAnimNotify()");
    
    // Регистрация метода в компонент
    engine->RegisterObjectMethod("AnimatorComponent", "void addNotify(const string &in clipName, float time, OnAnimNotify@ callback)",
                                 asFUNCTION(AddAnimatorNotify), asCALL_CDECL_OBJFIRST);
    
    engine->RegisterObjectMethod("AnimatorComponent", "void clearNotifies(const string &in clipName)",
                                 asMETHOD(AnimatorComponent, clearNotifies), asCALL_THISCALL);
    
    engine->RegisterObjectMethod("AnimatorComponent", "void clearAllNotifies()",
                                 asMETHOD(AnimatorComponent, clearAllNotifies), asCALL_THISCALL);
    
    engine->RegisterObjectMethod("AnimatorComponent",
                                 "Vector3 getBoneWorldPosition(int boneIndex) const",
                                 asMETHOD(AnimatorComponent, getBoneWorldPosition),
                                 asCALL_THISCALL);

}

void RegisterMovementComponent(asIScriptEngine* engine)
{
    engine->RegisterObjectType("MovementComponent", 0, asOBJ_REF | asOBJ_NOCOUNT);
    
    engine->RegisterObjectMethod("MovementComponent", "void AddMovementInput(const Vector3 &in, float)",
                                 asMETHOD(MovementComponent, addMovementInput), asCALL_THISCALL);
    
    engine->RegisterObjectMethod("MovementComponent", "void Jump()",
                                 asMETHOD(MovementComponent, jump), asCALL_THISCALL);
    
    engine->RegisterObjectMethod("MovementComponent", "bool IsGrounded()",
                                 asMETHOD(MovementComponent, isGrounded), asCALL_THISCALL);
    
//    engine->RegisterObjectMethod("MovementComponent", "bool IsWalking()",
//                                 asMETHOD(MovementComponent, isWalking), asCALL_THISCALL);
}

// Посредник для установки коллбэка из скрипта
static void SetOnTriggerEnter(ColliderComponent* collider, asIScriptFunction* asFunc)
{
    auto callback = std::make_shared<ScriptCallback>(asFunc);
    if (!collider) return;
    
    if (!*callback) {
        collider->onTriggerEnter = nullptr;
        return;
    }
    
    collider->onTriggerEnter = [callback](Entity* other) {
        InvokeScriptCallback(callback, "trigger callback", [other](asIScriptContext* context) {
            context->SetArgAddress(0, other);
        });
    };
}

void RegisterCollisionComponent(asIScriptEngine* engine)
{
    engine->RegisterObjectType("CollisionComponent", 0, asOBJ_REF | asOBJ_NOCOUNT);
    engine->RegisterObjectProperty("CollisionComponent", "bool enabled", asOFFSET(ColliderComponent, enabled));
}

static void Entity_GetScript_Generic(asIScriptGeneric *gen)
{
    // 1. Получаем указатель на объект Entity, у которого вызвали метод
    Entity* entity = reinterpret_cast<Entity*>(gen->GetObject());
    
    // 2. Получаем имя типа T из угловых скобок
    asIScriptFunction* func = gen->GetFunction();
    int typeId = func->GetSubTypeId();
    
    // Получаем имя типа в виде строки (например, "MyScriptClass")
    asIScriptEngine* engine = gen->GetEngine();
    asITypeInfo* typeInfo = engine->GetTypeInfoById(typeId);
    std::string typeName = typeInfo->GetName();
    
    // 3. Вызываем вашу C++ логику (теперь entity у нас уже есть)
    asIScriptObject* scriptInstance = AngelScriptRuntime::FindScriptObject(entity, typeName);
    
    // 4. Безопасно увеличиваем счетчик ссылок и возвращаем
    if (scriptInstance)
    {
        scriptInstance->AddRef();
    }
    gen->SetReturnAddress(scriptInstance);
}

void RegisterEntity(asIScriptEngine* engine)
{
    // Регистрируем Entity как тип-ссылку (без подсчета ссылок)
    engine->RegisterObjectType("Entity", 0, asOBJ_REF | asOBJ_NOCOUNT);
    
    engine->RegisterObjectProperty("Entity", "bool active", asOFFSET(Entity, m_isActive));
    
    // Регистрируем метод получения TransformComponent у Entity
    engine->RegisterObjectMethod("Entity", "TransformComponent@ GetTransform()",
                                 asMETHODPR(Entity, getComponent<TransformComponent>, (), TransformComponent*),
                                 asCALL_THISCALL);

    engine->RegisterObjectMethod("Entity", "AudioComponent@ GetAudio()",
                                 asMETHODPR(Entity, getComponent<AudioComponent>, (), AudioComponent*),
                                 asCALL_THISCALL);

    engine->RegisterObjectMethod("Entity", "AnimatorComponent@ GetAnimator()",
                                 asMETHODPR(Entity, getComponent<AnimatorComponent>, (), AnimatorComponent*),
                                 asCALL_THISCALL);

    engine->RegisterObjectMethod("Entity", "MovementComponent@ GetMovement()",
                                 asMETHODPR(Entity, getComponent<MovementComponent>, (), MovementComponent*),
                                 asCALL_THISCALL);

    engine->RegisterObjectMethod("Entity", "CollisionComponent@ GetCollider()",
                                 asMETHODPR(Entity, getComponent<ColliderComponent>, (), ColliderComponent*),
                                 asCALL_THISCALL);

    engine->RegisterObjectMethod("Entity", "LightComponent@ GetLight()",
                                asMETHODPR(Entity, getComponent<LightComponent>, (), LightComponent *),
                                 asCALL_THISCALL);

    engine->RegisterObjectMethod("Entity", "void AddImpulse(const Vector3 &in force, const Vector3 &in point)",
                                 asMETHODPR(Entity, addImpulse, (const glm::vec3&, const glm::vec3&), void),
                                 asCALL_THISCALL);
    
    engine->RegisterObjectMethod("Entity", "T@ GetScript<T>()",
                                 asFUNCTION(Entity_GetScript_Generic),
                                 asCALL_GENERIC);

    engine->RegisterObjectMethod("Entity", "const string& GetName() const",
                                 asMETHOD(Entity, GetName), asCALL_THISCALL);

    engine->RegisterObjectMethod("Entity", "bool HasTag(const string &in) const",
                                 asMETHOD(Entity, hasTag), asCALL_THISCALL);
    engine->RegisterObjectMethod("Entity", "void AddTag(const string &in)",
                                 asMETHOD(Entity, addTag), asCALL_THISCALL);
    engine->RegisterObjectMethod("Entity", "void RemoveTag(const string &in)",
                                 asMETHOD(Entity, removeTag), asCALL_THISCALL);
    
    
    
    engine->RegisterFuncdef("void OnTriggerEnterCallback(Entity@ other)");
    //engine->RegisterFuncdef("void OnCollisionEnter(Entity@ other)");
    
//    engine->RegisterObjectMethod("CollisionComponent", "void SetOnTriggerEnter(OnTriggerEnterCallback@)", asFUNCTION(SetOnTriggerEnter), asCALL_THISCALL);
    engine->RegisterGlobalFunction("float SetOnTriggerEnter(CollisionComponent@, OnTriggerEnterCallback@)", asFUNCTION(SetOnTriggerEnter), asCALL_CDECL);
    
//    engine->RegisterObjectProperty("CollisionComponent", "OnTriggerEnterCallback@ onTriggerEnter", asOFFSET(CollisionComponent, onTriggerEnterScript));
    //engine->RegisterObjectProperty("CollisionComponent", "OnCollisionEnterCallback@ onCollisionEnter", asOFFSET(CollisionComponent, onCollisionEnterScript));
}

