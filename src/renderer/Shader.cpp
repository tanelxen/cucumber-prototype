//
//  Shader.cpp
//  Cucumber
//
//  Created by Fedor Artemenkov on 26.08.26.
//

#include "Shader.h"
#include "ShaderSource.h"
#include "ShaderVariant.h"

void Shader::init(const char *filepath)
{
    ShaderSource src = LoadShaderSource(filepath);
    m_vertexTemplate = std::move(src.vertex);
    m_fragmentTemplate = std::move(src.fragment);
}

ShaderVariant* Shader::getVariant(FeatureMask key)
{
    auto it = m_variants.find(key);
    if (it != m_variants.end()) {
        return it->second.get();
    }
    
    std::string defines = "#version 410 core\n";
    
    if (key & ShaderFeature::HasAlbedoMap) defines += "#define HAS_ALBEDO_MAP\n";
    // if (key & ShaderFeature::HasNormalMap) defines += "#define HAS_NORMAL_MAP\n";
    if (key & ShaderFeature::HasSkinning)  defines += "#define HAS_SKINNING\n";
    if (key & ShaderFeature::HasShadows)   defines += "#define HAS_SHADOWS\n";
    // if (key & ShaderFeature::HasSpherical)   defines += "#define HAS_SH_LIGHT\n";
    if (key & ShaderFeature::HasLightMap)   defines += "#define HAS_LIGHT_MAP\n";
    if (key & ShaderFeature::HasAlphaTest) defines += "#define HAS_ALPHA_TEST\n";
    
    std::string vs_source = defines + m_vertexTemplate;
    std::string fs_source = defines + m_fragmentTemplate;
    
    auto newVariant = std::make_unique<ShaderVariant>();
    newVariant->init(vs_source.c_str(), fs_source.c_str());
    ShaderVariant* ptr = newVariant.get();
    
    m_variants[key] = std::move(newVariant);
    return ptr;
}
