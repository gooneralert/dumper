#include "resolve/resolve-content/resolve_content.h"
#include "core/add-offset/add_offset.h"
#include "instance/index-instances/index_instances.h"
#include "process/read-rstr/read_rstr.h"
#include <algorithm>
#include <map>
#include <string>
#include <vector>

void resolve_content() {
    // offsets of asset url strings, with the number of instances that hold one there
    auto scan = [](const char* klass) {
        std::map<uint32_t, int> votes;
        auto insts = g_inst.find(klass);
        if (insts == g_inst.end())
            return votes;
        for (uint64_t inst : insts->second)
            for (uint32_t o = 0x98; o < 0x600; o += 8) {
                std::string s = read_rstr(inst + o);
                if (s.rfind("rbxassetid://", 0) == 0 || s.rfind("rbxasset://", 0) == 0 || s.rfind("http://", 0) == 0 || s.rfind("https://", 0) == 0)
                    votes[o]++;
            }
        return votes;
    };
    // the sky keeps its eight texture strings in declaration order
    static const char* const sky[] = { "MoonTextureId", "SkyboxBk", "SkyboxDn", "SkyboxFt", "SkyboxLf", "SkyboxRt", "SkyboxUp", "SunTextureId" };
    std::map<uint32_t, int> v = scan("Sky");
    int top = 0;
    for (const auto& kv : v)
        top = std::max(top, kv.second);
    std::vector<uint32_t> offs;
    for (const auto& kv : v)
        if (kv.second * 2 >= top)
            offs.push_back(kv.first);
    if (offs.size() != sizeof(sky) / sizeof(*sky))
        return;
    for (size_t i = 0; i < offs.size(); i++)
        add_offset("Sky", sky[i], offs[i]);
    // a mesh holds the mesh string and the texture string one content slot apart
    uint32_t step = offs[1] - offs[0];
    for (const char* klass : { "MeshPart", "SpecialMesh" }) {
        std::map<uint32_t, int> m = scan(klass);
        uint32_t at = 0;
        int best = 0;
        for (const auto& kv : m) {
            auto n = m.find(kv.first + step);
            if (n != m.end() && kv.second + n->second > best) {
                best = kv.second + n->second;
                at = kv.first;
            }
        }
        if (best) {
            add_offset(klass, "MeshId", at);
            add_offset(klass, "TextureId", at + step);
            if (std::string(klass) == "MeshPart")
                add_offset(klass, "Texture", at + step);
        }
    }
}
