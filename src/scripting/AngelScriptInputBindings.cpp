#include "AngelScriptBindings.h"

#include "core/Input.h"

#include <angelscript.h>

#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>

#include <cassert>

static void RegisterInputEnums(asIScriptEngine* engine)
{
    int r;
    r = engine->RegisterEnum("KeyCode"); assert(r >= 0);
    
    r = engine->RegisterEnumValue("KeyCode", "Space", GLFW_KEY_SPACE); assert(r >= 0);
    r = engine->RegisterEnumValue("KeyCode", "Apostrophe", GLFW_KEY_APOSTROPHE); assert(r >= 0);
    r = engine->RegisterEnumValue("KeyCode", "Comma", GLFW_KEY_COMMA); assert(r >= 0);
    r = engine->RegisterEnumValue("KeyCode", "Minus", GLFW_KEY_MINUS); assert(r >= 0);
    r = engine->RegisterEnumValue("KeyCode", "Period", GLFW_KEY_PERIOD); assert(r >= 0);
    r = engine->RegisterEnumValue("KeyCode", "Slash", GLFW_KEY_SLASH); assert(r >= 0);

    r = engine->RegisterEnumValue("KeyCode", "Num0", GLFW_KEY_0); assert(r >= 0);
    r = engine->RegisterEnumValue("KeyCode", "Num1", GLFW_KEY_1); assert(r >= 0);
    r = engine->RegisterEnumValue("KeyCode", "Num2", GLFW_KEY_2); assert(r >= 0);
    r = engine->RegisterEnumValue("KeyCode", "Num3", GLFW_KEY_3); assert(r >= 0);
    r = engine->RegisterEnumValue("KeyCode", "Num4", GLFW_KEY_4); assert(r >= 0);
    r = engine->RegisterEnumValue("KeyCode", "Num5", GLFW_KEY_5); assert(r >= 0);
    r = engine->RegisterEnumValue("KeyCode", "Num6", GLFW_KEY_6); assert(r >= 0);
    r = engine->RegisterEnumValue("KeyCode", "Num7", GLFW_KEY_7); assert(r >= 0);
    r = engine->RegisterEnumValue("KeyCode", "Num8", GLFW_KEY_8); assert(r >= 0);
    r = engine->RegisterEnumValue("KeyCode", "Num9", GLFW_KEY_9); assert(r >= 0);
    r = engine->RegisterEnumValue("KeyCode", "Semicolon", GLFW_KEY_SEMICOLON); assert(r >= 0);
    r = engine->RegisterEnumValue("KeyCode", "Equal", GLFW_KEY_EQUAL); assert(r >= 0);

    r = engine->RegisterEnumValue("KeyCode", "A", GLFW_KEY_A); assert(r >= 0);
    r = engine->RegisterEnumValue("KeyCode", "B", GLFW_KEY_B); assert(r >= 0);
    r = engine->RegisterEnumValue("KeyCode", "C", GLFW_KEY_C); assert(r >= 0);
    r = engine->RegisterEnumValue("KeyCode", "D", GLFW_KEY_D); assert(r >= 0);
    r = engine->RegisterEnumValue("KeyCode", "E", GLFW_KEY_E); assert(r >= 0);
    r = engine->RegisterEnumValue("KeyCode", "F", GLFW_KEY_F); assert(r >= 0);
    r = engine->RegisterEnumValue("KeyCode", "G", GLFW_KEY_G); assert(r >= 0);
    r = engine->RegisterEnumValue("KeyCode", "H", GLFW_KEY_H); assert(r >= 0);
    r = engine->RegisterEnumValue("KeyCode", "I", GLFW_KEY_I); assert(r >= 0);
    r = engine->RegisterEnumValue("KeyCode", "J", GLFW_KEY_J); assert(r >= 0);
    r = engine->RegisterEnumValue("KeyCode", "K", GLFW_KEY_K); assert(r >= 0);
    r = engine->RegisterEnumValue("KeyCode", "L", GLFW_KEY_L); assert(r >= 0);
    r = engine->RegisterEnumValue("KeyCode", "M", GLFW_KEY_M); assert(r >= 0);
    r = engine->RegisterEnumValue("KeyCode", "N", GLFW_KEY_N); assert(r >= 0);
    r = engine->RegisterEnumValue("KeyCode", "O", GLFW_KEY_O); assert(r >= 0);
    r = engine->RegisterEnumValue("KeyCode", "P", GLFW_KEY_P); assert(r >= 0);
    r = engine->RegisterEnumValue("KeyCode", "Q", GLFW_KEY_Q); assert(r >= 0);
    r = engine->RegisterEnumValue("KeyCode", "R", GLFW_KEY_R); assert(r >= 0);
    r = engine->RegisterEnumValue("KeyCode", "S", GLFW_KEY_S); assert(r >= 0);
    r = engine->RegisterEnumValue("KeyCode", "T", GLFW_KEY_T); assert(r >= 0);
    r = engine->RegisterEnumValue("KeyCode", "U", GLFW_KEY_U); assert(r >= 0);
    r = engine->RegisterEnumValue("KeyCode", "V", GLFW_KEY_V); assert(r >= 0);
    r = engine->RegisterEnumValue("KeyCode", "W", GLFW_KEY_W); assert(r >= 0);
    r = engine->RegisterEnumValue("KeyCode", "X", GLFW_KEY_X); assert(r >= 0);
    r = engine->RegisterEnumValue("KeyCode", "Y", GLFW_KEY_Y); assert(r >= 0);
    r = engine->RegisterEnumValue("KeyCode", "Z", GLFW_KEY_Z); assert(r >= 0);

    r = engine->RegisterEnumValue("KeyCode", "LeftBracket", GLFW_KEY_LEFT_BRACKET); assert(r >= 0);
    r = engine->RegisterEnumValue("KeyCode", "Backslash", GLFW_KEY_BACKSLASH); assert(r >= 0);
    r = engine->RegisterEnumValue("KeyCode", "RightBracket", GLFW_KEY_RIGHT_BRACKET); assert(r >= 0);

    r = engine->RegisterEnumValue("KeyCode", "Escape", GLFW_KEY_ESCAPE); assert(r >= 0);
    r = engine->RegisterEnumValue("KeyCode", "Enter", GLFW_KEY_ENTER); assert(r >= 0);
    r = engine->RegisterEnumValue("KeyCode", "Tab", GLFW_KEY_TAB); assert(r >= 0);
    r = engine->RegisterEnumValue("KeyCode", "Backspace", GLFW_KEY_BACKSPACE); assert(r >= 0);
    r = engine->RegisterEnumValue("KeyCode", "Insert", GLFW_KEY_INSERT); assert(r >= 0);
    r = engine->RegisterEnumValue("KeyCode", "Delete", GLFW_KEY_DELETE); assert(r >= 0);
    r = engine->RegisterEnumValue("KeyCode", "Right", GLFW_KEY_RIGHT); assert(r >= 0);
    r = engine->RegisterEnumValue("KeyCode", "Left", GLFW_KEY_LEFT); assert(r >= 0);
    r = engine->RegisterEnumValue("KeyCode", "Down", GLFW_KEY_DOWN); assert(r >= 0);
    r = engine->RegisterEnumValue("KeyCode", "Up", GLFW_KEY_UP); assert(r >= 0);
    r = engine->RegisterEnumValue("KeyCode", "PageUp", GLFW_KEY_PAGE_UP); assert(r >= 0);
    r = engine->RegisterEnumValue("KeyCode", "PageDown", GLFW_KEY_PAGE_DOWN); assert(r >= 0);
    r = engine->RegisterEnumValue("KeyCode", "Home", GLFW_KEY_HOME); assert(r >= 0);
    r = engine->RegisterEnumValue("KeyCode", "End", GLFW_KEY_END); assert(r >= 0);
    r = engine->RegisterEnumValue("KeyCode", "CapsLock", GLFW_KEY_CAPS_LOCK); assert(r >= 0);
    r = engine->RegisterEnumValue("KeyCode", "ScrollLock", GLFW_KEY_SCROLL_LOCK); assert(r >= 0);
    r = engine->RegisterEnumValue("KeyCode", "NumLock", GLFW_KEY_NUM_LOCK); assert(r >= 0);
    r = engine->RegisterEnumValue("KeyCode", "PrintScreen", GLFW_KEY_PRINT_SCREEN); assert(r >= 0);
    r = engine->RegisterEnumValue("KeyCode", "Pause", GLFW_KEY_PAUSE); assert(r >= 0);

    r = engine->RegisterEnumValue("KeyCode", "F1", GLFW_KEY_F1); assert(r >= 0);
    r = engine->RegisterEnumValue("KeyCode", "F2", GLFW_KEY_F2); assert(r >= 0);
    r = engine->RegisterEnumValue("KeyCode", "F3", GLFW_KEY_F3); assert(r >= 0);
    r = engine->RegisterEnumValue("KeyCode", "F4", GLFW_KEY_F4); assert(r >= 0);
    r = engine->RegisterEnumValue("KeyCode", "F5", GLFW_KEY_F5); assert(r >= 0);
    r = engine->RegisterEnumValue("KeyCode", "F6", GLFW_KEY_F6); assert(r >= 0);
    r = engine->RegisterEnumValue("KeyCode", "F7", GLFW_KEY_F7); assert(r >= 0);
    r = engine->RegisterEnumValue("KeyCode", "F8", GLFW_KEY_F8); assert(r >= 0);
    r = engine->RegisterEnumValue("KeyCode", "F9", GLFW_KEY_F9); assert(r >= 0);
    r = engine->RegisterEnumValue("KeyCode", "F10", GLFW_KEY_F10); assert(r >= 0);
    r = engine->RegisterEnumValue("KeyCode", "F11", GLFW_KEY_F11); assert(r >= 0);
    r = engine->RegisterEnumValue("KeyCode", "F12", GLFW_KEY_F12); assert(r >= 0);
    r = engine->RegisterEnumValue("KeyCode", "F13", GLFW_KEY_F13); assert(r >= 0);
    r = engine->RegisterEnumValue("KeyCode", "F14", GLFW_KEY_F14); assert(r >= 0);
    r = engine->RegisterEnumValue("KeyCode", "F15", GLFW_KEY_F15); assert(r >= 0);
    r = engine->RegisterEnumValue("KeyCode", "F16", GLFW_KEY_F16); assert(r >= 0);
    r = engine->RegisterEnumValue("KeyCode", "F17", GLFW_KEY_F17); assert(r >= 0);
    r = engine->RegisterEnumValue("KeyCode", "F18", GLFW_KEY_F18); assert(r >= 0);
    r = engine->RegisterEnumValue("KeyCode", "F19", GLFW_KEY_F19); assert(r >= 0);
    r = engine->RegisterEnumValue("KeyCode", "F20", GLFW_KEY_F20); assert(r >= 0);
    r = engine->RegisterEnumValue("KeyCode", "F21", GLFW_KEY_F21); assert(r >= 0);
    r = engine->RegisterEnumValue("KeyCode", "F22", GLFW_KEY_F22); assert(r >= 0);
    r = engine->RegisterEnumValue("KeyCode", "F23", GLFW_KEY_F23); assert(r >= 0);
    r = engine->RegisterEnumValue("KeyCode", "F24", GLFW_KEY_F24); assert(r >= 0);
    r = engine->RegisterEnumValue("KeyCode", "F25", GLFW_KEY_F25); assert(r >= 0);

    /*
    r = engine->RegisterEnumValue("KeyCode", "KP0", GLFW_KEY_KP_0); assert(r >= 0);
    r = engine->RegisterEnumValue("KeyCode", "KP1", GLFW_KEY_KP_1); assert(r >= 0);
    r = engine->RegisterEnumValue("KeyCode", "KP2", GLFW_KEY_KP_2); assert(r >= 0);
    r = engine->RegisterEnumValue("KeyCode", "KP3", GLFW_KEY_KP_3); assert(r >= 0);
    r = engine->RegisterEnumValue("KeyCode", "KP4", GLFW_KEY_KP_4); assert(r >= 0);
    r = engine->RegisterEnumValue("KeyCode", "KP5", GLFW_KEY_KP_5); assert(r >= 0);
    r = engine->RegisterEnumValue("KeyCode", "KP6", GLFW_KEY_KP_6); assert(r >= 0);
    r = engine->RegisterEnumValue("KeyCode", "KP7", GLFW_KEY_KP_7); assert(r >= 0);
    r = engine->RegisterEnumValue("KeyCode", "KP8", GLFW_KEY_KP_8); assert(r >= 0);
    r = engine->RegisterEnumValue("KeyCode", "KP9", GLFW_KEY_KP_9); assert(r >= 0);
    r = engine->RegisterEnumValue("KeyCode", "KPDecimal", GLFW_KEY_KP_DECIMAL); assert(r >= 0);
    r = engine->RegisterEnumValue("KeyCode", "KPDivide", GLFW_KEY_KP_DIVIDE); assert(r >= 0);
    r = engine->RegisterEnumValue("KeyCode", "KPMultiply", GLFW_KEY_KP_MULTIPLY); assert(r >= 0);
    r = engine->RegisterEnumValue("KeyCode", "KPSubtract", GLFW_KEY_KP_SUBTRACT); assert(r >= 0);
    r = engine->RegisterEnumValue("KeyCode", "KPAdd", GLFW_KEY_KP_ADD); assert(r >= 0);
    r = engine->RegisterEnumValue("KeyCode", "KPEnter", GLFW_KEY_KP_ENTER); assert(r >= 0);
    r = engine->RegisterEnumValue("KeyCode", "KPEqual", GLFW_KEY_KP_EQUAL); assert(r >= 0);
    */

    r = engine->RegisterEnumValue("KeyCode", "LeftShift", GLFW_KEY_LEFT_SHIFT); assert(r >= 0);
    r = engine->RegisterEnumValue("KeyCode", "LeftControl", GLFW_KEY_LEFT_CONTROL); assert(r >= 0);
    r = engine->RegisterEnumValue("KeyCode", "LeftAlt", GLFW_KEY_LEFT_ALT); assert(r >= 0);
    r = engine->RegisterEnumValue("KeyCode", "LeftSuper", GLFW_KEY_LEFT_SUPER); assert(r >= 0);
    r = engine->RegisterEnumValue("KeyCode", "RightShift", GLFW_KEY_RIGHT_SHIFT); assert(r >= 0);
    r = engine->RegisterEnumValue("KeyCode", "RightControl", GLFW_KEY_RIGHT_CONTROL); assert(r >= 0);
    r = engine->RegisterEnumValue("KeyCode", "RightAlt", GLFW_KEY_RIGHT_ALT); assert(r >= 0);
    r = engine->RegisterEnumValue("KeyCode", "RightSuper", GLFW_KEY_RIGHT_SUPER); assert(r >= 0);
    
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

