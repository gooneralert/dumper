#include "reflect/scan-members/scan_members.h"
#include "image/find-section/find_section.h"
#include "image/load-image/load_image.h"
#include "process/attach/attach.h"
#include "rtti/scan-vtables/scan_vtables.h"
#include <unordered_map>

std::vector<Member> g_members;

void scan_members() {
    std::unordered_map<uint64_t, const std::string*> want;
    for (const auto& kv : g_vtable_names) {
        const std::string& n = kv.second;
        if (n.find("GetSet") != std::string::npos || n.find("GetImpl") != std::string::npos)
            continue;
        if (n.find("Descriptor@V") != std::string::npos || n.find("FuncDesc@V") != std::string::npos || n.find("EventDesc@V") != std::string::npos)
            want[g_base + kv.first] = &n;
    }
    uint32_t rva = 0, size = 0;
    find_section(".data", rva, size);
    for (uint32_t s = rva; s + 8 <= rva + size; s += 8) {
        auto it = want.find(*(const uint64_t*)(g_image.data() + s));
        if (it != want.end())
            g_members.push_back({ g_base + s, *it->second });
    }
}
