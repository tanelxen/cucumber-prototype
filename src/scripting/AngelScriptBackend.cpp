//
//  ScriptEngine.cpp
//  Cucumber
//
//  Created by Fedor Artemenkov on 03.09.26.
//

#include "AngelScriptRuntime.h"
#include "AngelScriptBindings.h"
#include "ScriptEngine.h"

#include "scene/SceneManager.h"
#include "scene/Entity.h"

#include "ui/GameUI_AS.h"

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
