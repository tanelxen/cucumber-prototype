#include "AngelScriptBindings.h"

#include <angelscript.h>
#include <glm/glm.hpp>

#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstdlib>
#include <random>

// Для asCALL_CDECL_OBJFIRST:
// Сначала идет ВЕКТОР (объект), затем аргумент из скрипта (float f)
static glm::vec3 Vec3MulFloat_ObjFirst(const glm::vec3& v, float f)
{
    return v * f;
}

// Для asCALL_CDECL_OBJLAST:
// Сначала идет аргумент из скрипта (float f), и только ПОТОМ ВЕКТОР (объект)
static glm::vec3 FloatMulVec3_ObjLast(float f, const glm::vec3 &v)
{
    return f * v;
}

// Умножение на число с присваиванием: vec *= float
// Возвращаем ссылку на vec& для поддержки цепочек вызовов в C++,
// но AngelScript ожидает возвращаемое значение в соответствии с сигнатурой.
static glm::vec3 &Vec3MulAssignFloat(float f, glm::vec3 &v)
{
    v *= f;
    return v;
}

// Операции между векторами (по значению)
static glm::vec3 Vec3AddVec3(const glm::vec3 &v1, const glm::vec3 &v2) { return v1 + v2; }
static glm::vec3 Vec3SubVec3(const glm::vec3 &v1, const glm::vec3 &v2) { return v1 - v2; }
static glm::vec3 Vec3MulVec3(const glm::vec3 &v1, const glm::vec3 &v2) { return v1 * v2; } // Покомпонентное

// С присваиванием (межвекторные)
static glm::vec3& Vec3AddAssignVec3(const glm::vec3& v2, glm::vec3& v1) { v1 += v2; return v1; }
static glm::vec3& Vec3SubAssignVec3(const glm::vec3& v2, glm::vec3& v1) { v1 -= v2; return v1; }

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

static glm::vec3 normalize(const glm::vec3& v)
{
    return glm::normalize(v);
}

static float my_sin(float a)
{
    return std::sin(a);
}

static float my_cos(float a)
{
    return std::cos(a);
}

static float abs_float(float a)
{
    return std::abs(a);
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
    engine->RegisterGlobalFunction("Vector3 normalize(const Vector3 &in)", asFUNCTION(normalize), asCALL_CDECL);
    
    engine->SetDefaultNamespace("Math");
    engine->RegisterGlobalFunction("float RandomFloat(float, float)", asFUNCTION(RandomFloat), asCALL_CDECL);
    engine->RegisterGlobalFunction("float RandomInt(int, int)", asFUNCTION(RandomInt), asCALL_CDECL);
    engine->RegisterGlobalFunction("float atan2(float, float)", asFUNCTION(atan2f), asCALL_CDECL);
    engine->RegisterGlobalFunction("int min(int, int)", asFUNCTION(min_int), asCALL_CDECL);
    engine->RegisterGlobalFunction("int max(int, int)", asFUNCTION(max_int), asCALL_CDECL);
    engine->RegisterGlobalFunction("float min(float, float)", asFUNCTION(min_float), asCALL_CDECL);
    engine->RegisterGlobalFunction("float max(float, float)", asFUNCTION(max_float), asCALL_CDECL);
    engine->RegisterGlobalFunction("float sin(float)", asFUNCTION(my_sin), asCALL_CDECL);
    engine->RegisterGlobalFunction("float cos(float)", asFUNCTION(my_cos), asCALL_CDECL);
    engine->RegisterGlobalFunction("float abs(float)", asFUNCTION(abs_float), asCALL_CDECL);
    engine->SetDefaultNamespace("");
}

