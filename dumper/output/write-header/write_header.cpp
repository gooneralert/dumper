#include "output/write-header/write_header.h"
#include "core/add-offset/add_offset.h"
#include <algorithm>
#include <ctime>
#include <fstream>
#include <vector>

void write_header(const char* path, const std::string& roblox, long long ms) {
    std::time_t now = std::time(nullptr);
    std::tm lt{};
    localtime_s(&lt, &now);
    char date[32];
    std::strftime(date, sizeof(date), "%Y-%m-%d %H:%M:%S", &lt);
    std::ofstream f(path, std::ios::binary);
    f << "/* ==============================================================\n"
      << " *  Dump Version   : 1.0\n"
      << " *  Dump Date      : " << date << "\n"
      << " *  Roblox Version : " << roblox << "\n"
      << " *  Time Taken     : " << ms << " ms\n"
      << " * ============================================================== */\n"
      << "#pragma once\n\n#include <cstdint>\n#include <string>\n\nnamespace Offsets {\n"
      << "    inline std::string ClientVersion = \"" << roblox << "\";\n\n";
    std::vector<std::string> done;
    for (const Offset& o : g_offsets) {
        if (std::find(done.begin(), done.end(), o.ns) != done.end())
            continue;
        done.push_back(o.ns);
        f << "    namespace " << o.ns << " {\n";
        for (const Offset& e : g_offsets)
            if (e.ns == o.ns)
                f << "         inline constexpr uintptr_t " << e.name << " = 0x" << std::hex << e.value << std::dec << ";\n";
        f << "    }\n\n";
    }
    f << "}\n";
}
