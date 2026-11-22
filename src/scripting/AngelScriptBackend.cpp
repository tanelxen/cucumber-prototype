//
//  ScriptEngine.cpp
//  Cucumber
//
//  Created by Fedor Artemenkov on 03.09.26.
//

#include "AngelScriptRuntime.h"
#include "ScriptEngine.h"

#include "components/AudioComponent.h"
#include "components/AnimatorComponent.h"
#include "components/TransformComponent.h"
#include "components/MovementComponent.h"
#include "components/CollisionComponent.h"
#include "components/LightComponent.h"


#include "core/Input.h"

#include "renderer/SpriteRenderer.h"
#include "renderer/ParticleSystem.h"
#include "renderer/DecalManager.h"

#include "scene/SceneManager.h"
#include "scene/Entity.h"
#include "scene/World.h"

#include "ui/GameUI.h"
#include "ui/GameUI_AS.h"

#include <glm/glm.hpp>

#include <scriptstdstring/scriptstdstring.h>
#include <scriptbuilder/scriptbuilder.h>
#include <scripthandle/scripthandle.h>
#include <scripthelper/scripthelper.h>
#include <scriptarray/scriptarray.h>

#include <filesystem>
#include <iostream>
#include <fstream>
#include <sstream>
#include <cassert>

static bool GenerateScriptPredefined(const asIScriptEngine* engine, const std::string& path);

bool AngelScriptRuntime::initialize(
    const std::string& scriptsFolder, const ScriptRuntimeOptions& options)
{
    if (!m_engine)
    {
        m_options = options;
        m_engine = asCreateScriptEngine();
        if (!m_engine) return false;

        m_engine->SetMessageCallback(asFUNCTION(messageCallback), this, asCALL_CDECL);

        RegisterStdString(m_engine);
        RegisterScriptHandle(m_engine);
        RegisterScriptArray(m_engine, true);

        m_context = m_engine->CreateContext();
        if (!m_context)
        {
            m_engine->ShutDownAndRelease();
            m_engine = nullptr;
            return false;
        }

        registerEngineApi(options);
    }
    else if (m_options.inputApi != options.inputApi ||
             m_options.sceneApi != options.sceneApi ||
             m_options.renderingApi != options.renderingApi ||
             m_options.uiApi != options.uiApi ||
             m_options.physicsApi != options.physicsApi)
    {
        std::cerr << "Cannot change script API options after runtime initialization" << std::endl;
        return false;
    }

    std::error_code filesystemError;
    std::filesystem::create_directories(scriptsFolder, filesystemError);
    if (filesystemError)
    {
        std::cerr << "Failed to create project scripts folder " << scriptsFolder
                  << ": " << filesystemError.message() << std::endl;
        return false;
    }
    if (options.generateEditorDefinitions &&
        !GenerateScriptPredefined(m_engine,
                                  (std::filesystem::path(scriptsFolder) / "as.predefined").string()))
    {
        std::cerr << "Failed to generate project script API definitions in "
                  << scriptsFolder << std::endl;
        return false;
    }
    
    std::cout << "Success to init AngelScript!" << std::endl;
    
#ifdef AS_PROCESS_METADATA
    std::cout << "AngelScript uses metadata" << std::endl;
#endif
    
    return true;
}

AngelScriptRuntime::~AngelScriptRuntime()
{
    if (m_context) m_context->Release();
    if (m_engine) m_engine->ShutDownAndRelease();
}

void AngelScriptRuntime::messageCallback(const asSMessageInfo* msg, void* param)
{
    auto* runtime = static_cast<AngelScriptRuntime*>(param);
    if (!runtime) return;
    
    ScriptLogMessage logMsg;
    logMsg.section = msg->section;
    logMsg.row = msg->row;
    logMsg.col = msg->col;
    logMsg.text = msg->message;
    
    // Определяем тип сообщения
    logMsg.type = ScriptLogType::Info;
    if (msg->type == asMSGTYPE_WARNING) logMsg.type = ScriptLogType::Warning;
    if (msg->type == asMSGTYPE_ERROR)   logMsg.type = ScriptLogType::Error;
    
    if (msg->type == asMSGTYPE_ERROR) {
        ScriptEngine::get().AddLogMessage(logMsg);
    }
    
//    {
//        std::string type = "INFO";
//        if (msg->type == asMSGTYPE_WARNING) type = "WARNING";
//        if (msg->type == asMSGTYPE_ERROR)   type = "ERROR";
//        
//        std::cout << msg->section << " (" << msg->row << ", " << msg->col << ") : "
//        << type << " : " << msg->message << std::endl;
//    }
}

void RegisterMath(asIScriptEngine* engine);
void RegisterTransformComponent(asIScriptEngine* engine);
void RegisterAudioComponent(asIScriptEngine* engine);
void RegisterAnimatorComponent(asIScriptEngine* engine);
void RegisterMovementComponent(asIScriptEngine* engine);
void RegisterCollisionComponent(asIScriptEngine* engine);
void RegisterLightComponent(asIScriptEngine *engine);
void RegisterEntity(asIScriptEngine* engine);
void RegisterScene(asIScriptEngine* engine);

void RegisterInputSystem(asIScriptEngine* engine);
void RegisterSpriteRenderer(asIScriptEngine* engine);
void RegisterPhysics(asIScriptEngine* engine);

void ScriptPrintCallback(const std::string& text)
{
    ScriptLogMessage msg;
    msg.type = ScriptLogType::ScriptPrint;
    msg.text = text;
    
    ScriptEngine::get().AddLogMessage(msg);
}

static Entity* FindEntityByName(const std::string& name)
{
    auto activeScene = SceneManager::Get().getActiveScene();
    return activeScene ? activeScene->findEntityByName(name) : nullptr;
}

// Сюда мы будем добавлять функции движка, доступные в скриптах
void AngelScriptRuntime::registerEngineApi(const ScriptRuntimeOptions& options)
{
    int r = m_engine->RegisterGlobalFunction("void print(const string &in)", asFUNCTION(ScriptPrintCallback), asCALL_CDECL);
    assert(r >= 0);
    
    RegisterMath(m_engine);
    RegisterTransformComponent(m_engine);
    RegisterAudioComponent(m_engine);
    RegisterAnimatorComponent(m_engine);
    RegisterMovementComponent(m_engine);
    RegisterCollisionComponent(m_engine);
    RegisterLightComponent(m_engine);
    
    if (options.sceneApi)
    {
        RegisterEntity(m_engine);
        RegisterScene(m_engine);
//        m_engine->RegisterGlobalFunction("ref@ _GetScript(Entity@ entity, const string &in name)", asFUNCTION(AngelScriptRuntime::GetScriptOnEntity), asCALL_CDECL);
        m_engine->RegisterGlobalFunction("Entity@ FindEntityByName(const string &in name)", asFUNCTION(FindEntityByName), asCALL_CDECL);
    }
    
    if (options.inputApi)
        RegisterInputSystem(m_engine);
    if (options.renderingApi)
        RegisterSpriteRenderer(m_engine);
    if (options.uiApi)
        RegisterGameUI(m_engine);
    if (options.physicsApi)
        RegisterPhysics(m_engine);
}

bool AngelScriptRuntime::compileAllScripts(const std::string& scriptsFolder)
{
    if (!m_engine) return false;
    return buildModule(m_builders[m_activeBuilderIndex], m_activeModuleName, scriptsFolder);
}

bool AngelScriptRuntime::prepareReload(const std::string& scriptsFolder)
{
    if (!m_engine || !m_pendingModuleName.empty() || m_reloadCommitted)
    {
        std::cerr << "Script reload is unavailable or already pending" << std::endl;
        return false;
    }

    ++m_reloadGeneration;
    m_pendingModuleName = "Game_Reload_" + std::to_string(m_reloadGeneration);
    const size_t candidateBuilderIndex = 1 - m_activeBuilderIndex;
    if (buildModule(m_builders[candidateBuilderIndex], m_pendingModuleName, scriptsFolder))
        return true;

    if (m_engine->DiscardModule(m_pendingModuleName.c_str()) < 0)
    {
        std::cerr << "Failed staging module could not be discarded and was retained: "
                  << m_pendingModuleName << std::endl;
        m_retiredModuleNames.push_back(m_pendingModuleName);
    }
    m_pendingModuleName.clear();
    return false;
}

bool AngelScriptRuntime::commitReload()
{
    if (!m_engine || m_pendingModuleName.empty() || m_reloadCommitted) return false;

    const size_t candidateBuilderIndex = 1 - m_activeBuilderIndex;
    m_previousBuilderIndex = m_activeBuilderIndex;
    m_previousModuleName = m_activeModuleName;
    m_activeBuilderIndex = candidateBuilderIndex;
    m_activeModuleName = std::move(m_pendingModuleName);
    m_pendingModuleName.clear();
    m_reloadCommitted = true;
    return true;
}

bool AngelScriptRuntime::finalizeReload()
{
    if (!m_engine || !m_reloadCommitted) return false;
    if (m_context) m_context->Unprepare();
    m_engine->GarbageCollect(asGC_FULL_CYCLE | asGC_DESTROY_GARBAGE);
    if (m_engine->DiscardModule(m_previousModuleName.c_str()) < 0)
    {
        m_retiredModuleNames.push_back(m_previousModuleName);
        std::cerr << "Old script module is still referenced and was retained: "
                  << m_previousModuleName << std::endl;
    }
    m_previousModuleName.clear();
    m_reloadCommitted = false;

    for (auto it = m_retiredModuleNames.begin(); it != m_retiredModuleNames.end();)
    {
        if (m_engine->DiscardModule(it->c_str()) >= 0)
            it = m_retiredModuleNames.erase(it);
        else
            ++it;
    }
    return true;
}

bool AngelScriptRuntime::rollbackReload()
{
    if (!m_engine || !m_reloadCommitted) return false;

    const std::string failedModuleName = m_activeModuleName;
    m_activeModuleName = std::move(m_previousModuleName);
    m_activeBuilderIndex = m_previousBuilderIndex;
    m_previousModuleName.clear();
    m_reloadCommitted = false;

    if (m_context) m_context->Unprepare();
    m_engine->GarbageCollect(asGC_FULL_CYCLE | asGC_DESTROY_GARBAGE);
    if (m_engine->DiscardModule(failedModuleName.c_str()) < 0)
    {
        std::cerr << "Rolled-back script module could not be discarded and was retained: "
                  << failedModuleName << std::endl;
        m_retiredModuleNames.push_back(failedModuleName);
    }

    for (auto it = m_retiredModuleNames.begin(); it != m_retiredModuleNames.end();)
    {
        if (m_engine->DiscardModule(it->c_str()) >= 0)
            it = m_retiredModuleNames.erase(it);
        else
            ++it;
    }
    return true;
}

void AngelScriptRuntime::cancelReload()
{
    if (!m_engine || m_pendingModuleName.empty() || m_reloadCommitted) return;
    if (m_engine->DiscardModule(m_pendingModuleName.c_str()) < 0)
    {
        std::cerr << "Cancelled staging module could not be discarded and was retained: "
                  << m_pendingModuleName << std::endl;
        m_retiredModuleNames.push_back(m_pendingModuleName);
    }
    m_pendingModuleName.clear();
}

bool AngelScriptRuntime::buildModule(
    CScriptBuilder& builder, const std::string& moduleName, const std::string& scriptsFolder)
{
    std::error_code filesystemError;
    const bool hasScriptsFolder = std::filesystem::exists(scriptsFolder, filesystemError);
    if (filesystemError)
    {
        std::cerr << "Invalid scripts folder: " << scriptsFolder << std::endl;
        return false;
    }
    if (hasScriptsFolder && !std::filesystem::is_directory(scriptsFolder, filesystemError))
    {
        std::cerr << "Invalid scripts folder: " << scriptsFolder << std::endl;
        return false;
    }
    if (filesystemError)
    {
        std::cerr << "Failed to inspect scripts folder: " << filesystemError.message() << std::endl;
        return false;
    }

    int r = builder.StartNewModule(m_engine, moduleName.c_str());
    if (r < 0) return false;
    
    const char* entityScriptCode = m_options.sceneApi
        ? "abstract class EntityScript {"
          "    Entity@ GetOwner() { return m_owner; }"
          "    TransformComponent@ GetTransform() { return m_owner.GetTransform(); }"
          "    Scene@ GetScene() { return m_scene; }"
//          "    ref@ GetScript(const string &in className) { return _GetScript(m_owner, className); }"
          "    void start() { }"
          "    void update(float dt) { }"
          "    private void _Init(Entity@ owner, Scene@ scene) { @m_owner = owner; @m_scene = scene; }"
          "    private Entity@ m_owner;"
          "    private Scene@ m_scene;"
          "}"
        : "abstract class EntityScript {"
          "    void start() { }"
          "    void update(float dt) { }"
          "    private void _Init() { }"
          "}";

    r = builder.AddSectionFromMemory("common", entityScriptCode);
    if (r < 0) return false;
    
    if (hasScriptsFolder)
    {
        for (const auto& entry : std::filesystem::recursive_directory_iterator(scriptsFolder))
        {
            if (entry.is_regular_file() && entry.path().extension() == ".as")
            {
                std::string sectionName = entry.path().string();

                std::ifstream file(entry.path());
                if (!file.is_open()) {
                    std::cerr << "Failed to open script file: " << sectionName << std::endl;
                    return false;
                }

                std::stringstream buffer;
                buffer << file.rdbuf();
                std::string scriptCode = buffer.str();

                r = builder.AddSectionFromMemory(sectionName.c_str(), scriptCode.c_str());

                if (r < 0) {
                    std::cout << "Failed to add " << sectionName << std::endl;
                    return false;
                }
            }
        }
    }
    
    r = builder.BuildModule();
    if (r < 0) {
        std::cout << "Compilation failed for game scripts! code:" << r << std::endl;
        return false;
    }
    
    std::cout << "Scripts compiled into module " << moduleName << std::endl;
    return true;
}

std::vector<std::string> AngelScriptRuntime::getPropertyMetadata(
    int typeId, int propertyIndex)
{
    return m_builders[m_activeBuilderIndex].GetMetadataForTypeProperty(typeId, propertyIndex);
}

// Для asCALL_CDECL_OBJFIRST:
// Сначала идет ВЕКТОР (объект), затем аргумент из скрипта (float f)
glm::vec3 Vec3MulFloat_ObjFirst(const glm::vec3& v, float f)
{
    return v * f;
}

// Для asCALL_CDECL_OBJLAST:
// Сначала идет аргумент из скрипта (float f), и только ПОТОМ ВЕКТОР (объект)
glm::vec3 FloatMulVec3_ObjLast(float f, const glm::vec3& v)
{
    return f * v;
}

// Умножение на число с присваиванием: vec *= float
// Возвращаем ссылку на vec& для поддержки цепочек вызовов в C++,
// но AngelScript ожидает возвращаемое значение в соответствии с сигнатурой.
glm::vec3& Vec3MulAssignFloat(float f, glm::vec3& v)
{
    v *= f;
    return v;
}

// Операции между векторами (по значению)
glm::vec3 Vec3AddVec3(const glm::vec3& v1, const glm::vec3& v2) { return v1 + v2; }
glm::vec3 Vec3SubVec3(const glm::vec3& v1, const glm::vec3& v2) { return v1 - v2; }
glm::vec3 Vec3MulVec3(const glm::vec3& v1, const glm::vec3& v2) { return v1 * v2; } // Покомпонентное

// С присваиванием (межвекторные)
glm::vec3& Vec3AddAssignVec3(const glm::vec3& v2, glm::vec3& v1) { v1 += v2; return v1; }
glm::vec3& Vec3SubAssignVec3(const glm::vec3& v2, glm::vec3& v1) { v1 -= v2; return v1; }

#include <random>
static float RandomFloat(float min, float max)
{
    static std::mt19937 gen(std::random_device{}());
    std::uniform_real_distribution<float> dis(min, max);
    return dis(gen);
}

static float RandomInt(int min, int max)
{
    return min + rand() % (max - min + 1);
}

static int min_int(int a, int b)
{
    return std::min(a, b);
}

static float min_float(float a, float b)
{
    return std::min(a, b);
}

static int max_int(int a, int b)
{
    return std::max(a, b);
}

static float max_float(float a, float b)
{
    return std::max(a, b);
}

static float dot(const glm::vec3& v1, const glm::vec3& v2)
{
    return glm::dot(v1, v2);
}

static float distance(const glm::vec3& v1, const glm::vec3& v2)
{
    return glm::distance(v1, v2);
}

static float length(const glm::vec3& v)
{
    return glm::length(v);
}

static float my_sin(float a)
{
    return sin(a);
}

void RegisterMath(asIScriptEngine* engine)
{
    int r;
    
    // 1. Регистрируем тип Vector3 (сопоставляем с glm::vec3)
    r = engine->RegisterObjectType("Vector3", sizeof(glm::vec3),
                                   asOBJ_VALUE | asOBJ_POD | asOBJ_APP_CLASS_C | asOBJ_APP_CLASS_ALLFLOATS); assert(r >= 0);
    
    // 2. Регистрируем свойства (поля x, y, z)
    r = engine->RegisterObjectProperty("Vector3", "float x", asOFFSET(glm::vec3, x)); assert(r >= 0);
    r = engine->RegisterObjectProperty("Vector3", "float y", asOFFSET(glm::vec3, y)); assert(r >= 0);
    r = engine->RegisterObjectProperty("Vector3", "float z", asOFFSET(glm::vec3, z)); assert(r >= 0);
    
    // 3. Регистрируем конструкторы
    // Стандартный конструктор Vector3()
    r = engine->RegisterObjectBehaviour("Vector3", asBEHAVE_CONSTRUCT, "void f()",
                                        asFUNCTION(+[](void* memory) { new(memory) glm::vec3(0.0f); }), asCALL_CDECL_OBJLAST); assert(r >= 0);
    
    // Конструктор с параметрами Vector3(x, y, z)
    r = engine->RegisterObjectBehaviour("Vector3", asBEHAVE_CONSTRUCT, "void f(float, float, float)",
                                        asFUNCTION(+[](float x, float y, float z, void* memory) { new(memory) glm::vec3(x, y, z); }), asCALL_CDECL_OBJLAST); assert(r >= 0);
    
    
    // Регистрируем поведение списка инициализации с паттерном "{float, float, float}"
    engine->RegisterObjectBehaviour("Vector3", asBEHAVE_LIST_CONSTRUCT, "void f(const int &in list) {float, float, float}",
                                    asFUNCTION(+[](const glm::vec3* listBuffer, void* memory) { new(memory) glm::vec3(*listBuffer); }), asCALL_CDECL_OBJLAST);
    
    
    // Vec3 * float (Объект Vec3 слева, значит OBJFIRST. В C++ функции: Vec3, затем float)
    engine->RegisterObjectMethod("Vector3", "Vector3 opMul(float) const",
                                 asFUNCTION(Vec3MulFloat_ObjFirst), asCALL_CDECL_OBJFIRST);
    
    // float * Vec3 (Объект Vec3 справа от знака *, но для AngelScript это opMul_r.
    // Флаг OBJLAST заставит AngelScript передать Vec3 ПОСЛЕДНИМ аргументом в C++ функцию: float, затем Vec3)
    engine->RegisterObjectMethod("Vector3", "Vector3 opMul_r(float) const",
                                 asFUNCTION(FloatMulVec3_ObjLast), asCALL_CDECL_OBJLAST);

    
    // --- 2. Операции МЕЖДУ векторами ---
    
    // Сложение (v1 + v2)
    r = engine->RegisterObjectMethod("Vector3", "Vector3 opAdd(const Vector3 &in) const",
                                     asFUNCTION(Vec3AddVec3), asCALL_CDECL_OBJFIRST); assert(r >= 0);
    
    // Вычитание (v1 - v2)
    r = engine->RegisterObjectMethod("Vector3", "Vector3 opSub(const Vector3 &in) const",
                                     asFUNCTION(Vec3SubVec3), asCALL_CDECL_OBJFIRST); assert(r >= 0);
    
    // Покомпонентное умножение (v1 * v2)
    r = engine->RegisterObjectMethod("Vector3", "Vector3 opMul(const Vector3 &in) const",
                                     asFUNCTION(Vec3MulVec3), asCALL_CDECL_OBJFIRST); assert(r >= 0);
    
    // --- 3. Операции между векторами с присваиванием (+=, -=) ---
    
    // v1 += v2
    r = engine->RegisterObjectMethod("Vector3", "Vector3& opAddAssign(const Vector3 &in)",
                                     asFUNCTION(Vec3AddAssignVec3), asCALL_CDECL_OBJLAST); assert(r >= 0);
    
    // v1 -= v2
    r = engine->RegisterObjectMethod("Vector3", "Vector3& opSubAssign(const Vector3 &in)",
                                     asFUNCTION(Vec3SubAssignVec3), asCALL_CDECL_OBJLAST); assert(r >= 0);
    
    engine->RegisterGlobalFunction("float dot(const Vector3 &in, const Vector3 &in)", asFUNCTION(dot), asCALL_CDECL);
    engine->RegisterGlobalFunction("float distance(const Vector3 &in, const Vector3 &in)", asFUNCTION(distance), asCALL_CDECL);
    engine->RegisterGlobalFunction("float length(const Vector3 &in)", asFUNCTION(length), asCALL_CDECL);
    
    engine->SetDefaultNamespace("Math");
    engine->RegisterGlobalFunction("float RandomFloat(float, float)", asFUNCTION(RandomFloat), asCALL_CDECL);
    engine->RegisterGlobalFunction("float RandomInt(int, int)", asFUNCTION(RandomInt), asCALL_CDECL);
    engine->RegisterGlobalFunction("float atan2(float, float)", asFUNCTION(atan2f), asCALL_CDECL);
    engine->RegisterGlobalFunction("int min(int, int)", asFUNCTION(min_int), asCALL_CDECL);
    engine->RegisterGlobalFunction("int max(int, int)", asFUNCTION(max_int), asCALL_CDECL);
    engine->RegisterGlobalFunction("float min(float, float)", asFUNCTION(min_float), asCALL_CDECL);
    engine->RegisterGlobalFunction("float max(float, float)", asFUNCTION(max_float), asCALL_CDECL);
    engine->RegisterGlobalFunction("float sin(float)", asFUNCTION(my_sin), asCALL_CDECL);
    engine->SetDefaultNamespace("");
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
    engine->RegisterObjectProperty("AnimatorComponent", "OnClipFinishedCallback@ onClipFinished", asOFFSET(AnimatorComponent, m_onClipFinishedCallback));
    
    engine->RegisterFuncdef("void OnAnimEventCallback(const string &in eventName, const string &in eventParam)");
    engine->RegisterObjectProperty("AnimatorComponent", "OnAnimEventCallback@ onAnimEvent", asOFFSET(AnimatorComponent, onAnimEvent));
    
    // Сигнатура функции, которая выполнится в момент нотифая
    engine->RegisterFuncdef("void OnAnimNotify()");
    
    // Регистрация метода в компонент
    engine->RegisterObjectMethod("AnimatorComponent", "void addNotify(const string &in clipName, float time, OnAnimNotify@ callback)",
                                 asMETHOD(AnimatorComponent, addNotify), asCALL_THISCALL);
    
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
static void SetOnTriggerEnter(CollisionComponent* collider, asIScriptFunction* asFunc)
{
    if (!collider) return;
    
    if (asFunc == nullptr) {
        collider->onTriggerEnter = nullptr;
        return;
    }
    
    // Заворачиваем вызов AngelScript в std::function
    collider->onTriggerEnter = [asFunc](Entity* other) {
        asIScriptEngine* engine = asFunc->GetEngine();
        asIScriptContext* ctx = engine->CreateContext();
        ctx->Prepare(asFunc);
        ctx->SetArgAddress(0, other);
        ctx->Execute();
        ctx->Release();
    };
}

void RegisterCollisionComponent(asIScriptEngine* engine)
{
    engine->RegisterObjectType("CollisionComponent", 0, asOBJ_REF | asOBJ_NOCOUNT);
    engine->RegisterObjectProperty("CollisionComponent", "bool enabled", asOFFSET(CollisionComponent, enabled));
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
                                 asMETHODPR(Entity, getComponent<CollisionComponent>, (), CollisionComponent*),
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

void RegisterInputEnums(asIScriptEngine* engine)
{
    int r;
    // Регистрируем перечисление для клавиш
    r = engine->RegisterEnum("KeyCode"); assert(r >= 0);
    
    // Привязываем ваши коды клавиш движка (здесь пример для GLFW, замените на свои)
    r = engine->RegisterEnumValue("KeyCode", "Space",    32);  assert(r >= 0);
    r = engine->RegisterEnumValue("KeyCode", "A",        65);  assert(r >= 0);
    r = engine->RegisterEnumValue("KeyCode", "D",        68);  assert(r >= 0);
    r = engine->RegisterEnumValue("KeyCode", "W",        87);  assert(r >= 0);
    r = engine->RegisterEnumValue("KeyCode", "S",        83);  assert(r >= 0);
    r = engine->RegisterEnumValue("KeyCode", "R",        82);  assert(r >= 0);
    r = engine->RegisterEnumValue("KeyCode", "C",        67);  assert(r >= 0);
    r = engine->RegisterEnumValue("KeyCode", "Escape",   256); assert(r >= 0);
    
    // Аналогично для мыши
    r = engine->RegisterEnum("MouseButton"); assert(r >= 0);
    r = engine->RegisterEnumValue("MouseButton", "Left",   0); assert(r >= 0);
    r = engine->RegisterEnumValue("MouseButton", "Right",  1); assert(r >= 0);
}

void RegisterInputSystem(asIScriptEngine* engine)
{
    int r;
    
    // Сначала регистрируем enums
    RegisterInputEnums(engine);
    
    // Открываем пространство имен "Input"
    r = engine->SetDefaultNamespace("Input"); assert(r >= 0);
    
    // Регистрируем глобальные функции внутри этого пространства имен
    r = engine->RegisterGlobalFunction("bool GetKey(KeyCode key)", asFUNCTION(Input::isKeyPressed), asCALL_CDECL); assert(r >= 0);
    r = engine->RegisterGlobalFunction("bool GetKeyJustPressed(KeyCode key)", asFUNCTION(Input::isKeyJustPressed), asCALL_CDECL); assert(r >= 0);
    r = engine->RegisterGlobalFunction("bool GetKeyDown(KeyCode key)", asFUNCTION(Input::isKeyClicked), asCALL_CDECL); assert(r >= 0);
    
    // Регистрация позиции мыши (возвращает Vector3 по значению)
    r = engine->RegisterGlobalFunction("float GetMouseOffsetX()", asFUNCTION(Input::getMouseOffsetX), asCALL_CDECL); assert(r >= 0);
    r = engine->RegisterGlobalFunction("float GetMouseOffsetY()", asFUNCTION(Input::getMouseOffsetY), asCALL_CDECL); assert(r >= 0);
    
    r = engine->RegisterGlobalFunction("bool GetLeftMouseButtonPressed()", asFUNCTION(Input::isLeftMouseButtonPressed), asCALL_CDECL); assert(r >= 0);
    r = engine->RegisterGlobalFunction("bool GetLeftMouseButtonJustPressed()", asFUNCTION(Input::isLeftMouseButtonJustPressed), asCALL_CDECL); assert(r >= 0);
    r = engine->RegisterGlobalFunction("bool GetLeftMouseButtonClicked()", asFUNCTION(Input::isLeftMouseButtonClicked), asCALL_CDECL); assert(r >= 0);
    
    r = engine->RegisterGlobalFunction("bool GetRightMouseButton()", asFUNCTION(Input::isRightMouseButtonPressed), asCALL_CDECL); assert(r >= 0);
    
    r = engine->RegisterGlobalFunction("void SetCursorEnabled(bool state)", asFUNCTION(Input::setCursorEnabled), asCALL_CDECL); assert(r >= 0);
    
    // Сбрасываем пространство имен обратно в глобальное, чтобы не сломать регистрацию других систем
    r = engine->SetDefaultNamespace(""); assert(r >= 0);
}

static void AddBillboardShort(int textureId, glm::vec3 position, float scale, float zRot)
{
    SpriteRenderer::AddBillboard(textureId, position, scale, zRot);
}

void RegisterSpriteRenderer(asIScriptEngine* engine)
{
    engine->SetDefaultNamespace("SpriteRenderer");
    engine->RegisterGlobalFunction("int preloadTexture(const string &in)", asFUNCTION(SpriteRenderer::PreloadProjectTexture), asCALL_CDECL);
    engine->RegisterGlobalFunction("void AddBillboard(int, Vector3, float, float)", asFUNCTION(AddBillboardShort), asCALL_CDECL);
    engine->SetDefaultNamespace("");
    
    // Регистрируем функцию в глобальном пространстве AngelScript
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
    
    
    engine->SetDefaultNamespace("DecalManager");
    engine->RegisterGlobalFunction("void AddDecal(int textureId, Vector3 position, Vector3 normal, float size, float lifespan)",
                                   asFUNCTION(DecalManager::AddDecal), asCALL_CDECL);
    engine->SetDefaultNamespace("");
}

static void ConstructLayout(void* memory) {
    new(memory) GameUI::Layout();
}

static void CopyConstructLayout(const GameUI::Layout& other, void* memory) {
    new(memory) GameUI::Layout(other);
}

static void DestructLayout(void* memory) {
    reinterpret_cast<GameUI::Layout*>(memory)->~Layout();
}

#include "physics/PhysicsCommon.h"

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

#include <format>
#include <fstream>
#include <string_view>

namespace
{
    template <class Stream>
    void printEnumList(const asIScriptEngine* engine, Stream& stream)
    {
        for (int i = 0; i < engine->GetEnumCount(); i++)
        {
            const auto e = engine->GetEnumByIndex(i);
            if (not e) continue;
            const std::string_view ns = e->GetNamespace();
            if (not ns.empty()) stream << std::format("namespace {} {{\n", ns);
            stream << std::format("enum {} {{\n", e->GetName());
            for (int j = 0; j < e->GetEnumValueCount(); ++j)
            {
                stream << std::format("\t{}", e->GetEnumValueByIndex(j, nullptr));
                if (j < e->GetEnumValueCount() - 1) stream << ",";
                stream << "\n";
            }
            stream << "}\n\n";
            if (not ns.empty()) stream << "}\n";
        }
    }
    
    template <class Stream>
    void printClassTypeList(const asIScriptEngine* engine, Stream& stream)
    {
        for (int i = 0; i < engine->GetObjectTypeCount(); i++)
        {
            const auto t = engine->GetObjectTypeByIndex(i);
            if (not t) continue;
            
            const std::string_view ns = t->GetNamespace();
            if (not ns.empty()) stream << std::format("namespace {} {{\n", ns);
            
            stream << std::format("class {}", t->GetName());
            if (t->GetSubTypeCount() > 0)
            {
                stream << "<";
                for (int sub = 0; sub < t->GetSubTypeCount(); ++sub)
                {
                    if (sub < t->GetSubTypeCount() - 1) stream << ", ";
                    const auto st = t->GetSubType(sub);
                    stream << st->GetName();
                }
                
                stream << ">";
            }
            
            stream << " {\n";
            for (int j = 0; j < t->GetBehaviourCount(); ++j)
            {
                asEBehaviours behaviours;
                const auto f = t->GetBehaviourByIndex(j, &behaviours);
                if (behaviours == asBEHAVE_CONSTRUCT
                    || behaviours == asBEHAVE_DESTRUCT)
                {
                    stream << std::format("\t{};\n", f->GetDeclaration(false, true, true));
                }
            }
            for (int j = 0; j < t->GetMethodCount(); ++j)
            {
                const auto m = t->GetMethodByIndex(j);
                stream << std::format("\t{};\n", m->GetDeclaration(false, true, true));
            }
            for (int j = 0; j < t->GetPropertyCount(); ++j)
            {
                stream << std::format("\t{};\n", t->GetPropertyDeclaration(j, true));
            }
            for (int j = 0; j < t->GetChildFuncdefCount(); ++j)
            {
                stream << std::format("\tfuncdef {};\n",
                                      t->GetChildFuncdef(j)->GetFuncdefSignature()->GetDeclaration(false));
            }
            stream << "}\n\n";
            if (not ns.empty()) stream << "}\n";
        }
    }
    
    template <class Stream>
    void printGlobalFunctionList(const asIScriptEngine* engine, Stream& stream)
    {
        for (int i = 0; i < engine->GetGlobalFunctionCount(); i++)
        {
            const auto f = engine->GetGlobalFunctionByIndex(i);
            if (not f) continue;
            const std::string_view ns = f->GetNamespace();
            if (not ns.empty()) stream << std::format("namespace {} {{ ", ns);
            stream << std::format("{};", f->GetDeclaration(false, false, true));
            if (not ns.empty()) stream << " }";
            stream << "\n\n";
        }
    }
    
    template <class Stream>
    void printGlobalPropertyList(const asIScriptEngine* engine, Stream& stream)
    {
        for (int i = 0; i < engine->GetGlobalPropertyCount(); i++)
        {
            const char* name;
            const char* ns0;
            int type;
            engine->GetGlobalPropertyByIndex(i, &name, &ns0, &type, nullptr, nullptr, nullptr, nullptr);
            
            const std::string t = engine->GetTypeDeclaration(type, true);
            if (t.empty()) continue;
            
            std::string_view ns = ns0;
            if (not ns.empty()) stream << std::format("namespace {} {{ ", ns);
            
            stream << std::format("{} {};", t, name);
            if (not ns.empty()) stream << " }";
            stream << "\n\n";
        }
    }
    
    template <class Stream>
    void printGlobalTypedef(const asIScriptEngine* engine, Stream& stream)
    {
//        for (int i = 0; i < engine->GetTypedefCount(); ++i)
//        {
//            const auto type = engine->GetTypedefByIndex(i);
//            if (not type) continue;
//            const std::string_view ns = type->GetNamespace();
//            if (not ns.empty()) stream << std::format("namespace {} {{\n", ns);
//            stream << std::format(
//                                  "typedef {} {};\n", engine->GetTypeDeclaration(type->GetTypedefTypeId()), type->GetName());
//            if (not ns.empty()) stream << "}\n";
//        }
    }
    
    template <class Stream>
    void printBaseClass(const asIScriptEngine* engine, Stream& stream)
    {
        stream << "abstract class EntityScript {\n";
        stream << "    Entity@ GetOwner();\n";
        stream << "    TransformComponent@ GetTransform();\n";
        stream << "    Scene@ GetScene();\n";
        stream << "    ref@ GetScript(const string &in className);\n";
        stream << "    void start();\n";
        stream << "    void update(float dt);\n";
        stream << "}\n\n";
    }
}

/// @brief Generate 'as.predefined' file, which contains all defined symbols in C++. It is used by the language server.
static bool GenerateScriptPredefined(const asIScriptEngine* engine, const std::string& path)
{
    assert(path.ends_with("as.predefined"));
    
    std::ofstream stream{path};
    if (!stream) return false;
    
    stream << "// ===================================================\n";
    stream << "// АВТОГЕНЕРИРУЕМОЕ API ДВИЖКА ДЛЯ АВТОДОПОЛНЕНИЯ\n";
    stream << "// НЕ РЕДАКТИРУЙТЕ ЭТОТ ФАЙЛ ВРУЧНУЮ\n";
    stream << "// ===================================================\n\n";
    
    printEnumList(engine, stream);
    
    printClassTypeList(engine, stream);
    
    printGlobalFunctionList(engine, stream);
    
    printGlobalPropertyList(engine, stream);
    
    printGlobalTypedef(engine, stream);
    
    printBaseClass(engine, stream);
    return static_cast<bool>(stream);
}
