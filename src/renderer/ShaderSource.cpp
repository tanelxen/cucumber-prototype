//
//  ShaderSource.cpp
//  Cucumber
//

#include "ShaderSource.h"

#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <set>

namespace fs = std::filesystem;

namespace
{
    enum Section { SectionNone = -1, SectionVertex = 0, SectionFragment = 1 };

    constexpr int kMaxIncludeDepth = 16;

    class Loader
    {
    public:
        std::string sections[2];
        bool failed = false;

        // fixedSection == SectionNone для корневого файла (секции задают маркеры #shader);
        // для include секция определяется местом директивы.
        void process(const fs::path& file, Section fixedSection, int depth)
        {
            std::ifstream stream(file);
            if (!stream.is_open())
            {
                std::cerr << "Shader error: failed to open '" << file.string() << "'" << std::endl;
                failed = true;
                return;
            }

            Section current = fixedSection;
            std::string line;

            while (std::getline(stream, line))
            {
                if (fixedSection == SectionNone && startsWith(line, "#shader"))
                {
                    if (line.find("vertex") != std::string::npos)        current = SectionVertex;
                    else if (line.find("fragment") != std::string::npos) current = SectionFragment;
                    continue;
                }

                if (startsWith(line, "#include"))
                {
                    include(file, line, current, depth);
                    continue;
                }

                if (current != SectionNone)
                {
                    sections[current] += line;
                    sections[current] += '\n';
                }
            }
        }

    private:
        std::set<fs::path> m_included[2];

        static bool startsWith(const std::string& line, const char* prefix)
        {
            const size_t first = line.find_first_not_of(" \t");
            return first != std::string::npos && line.compare(first, std::strlen(prefix), prefix) == 0;
        }

        void include(const fs::path& from, const std::string& line, Section section, int depth)
        {
            const size_t open = line.find('"');
            const size_t close = line.rfind('"');
            if (open == std::string::npos || close == open)
            {
                std::cerr << "Shader error: bad #include in '" << from.string() << "': " << line << std::endl;
                failed = true;
                return;
            }

            if (section == SectionNone)
            {
                std::cerr << "Shader error: #include before #shader in '" << from.string() << "'" << std::endl;
                failed = true;
                return;
            }

            if (depth >= kMaxIncludeDepth)
            {
                std::cerr << "Shader error: #include nesting too deep in '" << from.string() << "'" << std::endl;
                failed = true;
                return;
            }

            const fs::path target =
                (from.parent_path() / line.substr(open + 1, close - open - 1)).lexically_normal();

            if (!m_included[section].insert(target).second) return;   // уже вставлен в эту секцию

            process(target, section, depth + 1);
        }
    };
}

ShaderSource LoadShaderSource(const std::string& path)
{
    Loader loader;
    loader.process(fs::path(path), SectionNone, 0);

    ShaderSource result;
    result.vertex = std::move(loader.sections[SectionVertex]);
    result.fragment = std::move(loader.sections[SectionFragment]);
    result.ok = !loader.failed && !result.vertex.empty() && !result.fragment.empty();

    if (!result.ok && !loader.failed)
    {
        std::cerr << "Shader error: '" << path << "' has no vertex or fragment section" << std::endl;
    }
    return result;
}
