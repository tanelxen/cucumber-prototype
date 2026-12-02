//
//  ShaderSource.h
//  Cucumber
//

#pragma once

#include <string>

struct ShaderSource
{
    std::string vertex;
    std::string fragment;
    bool ok = false;
};

// Читает файл с разметкой "#shader vertex" / "#shader fragment" и раскрывает
//     #include "относительный/путь.glsl"
// Путь считается от файла, в котором стоит директива. Правила:
//   - include вставляется в ту секцию, где стоит директива;
//   - в каждую секцию один и тот же файл попадает не более одного раза (защита от повторов);
//   - внутри include маркеры "#shader" игнорируются, вложенные include разрешены (глубина <= 16);
//   - "#version" в include-файлах быть не должно: его добавляет Shader::getVariant.
ShaderSource LoadShaderSource(const std::string& path);
