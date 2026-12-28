#include "reflect/derive-func-layout/derive_func_layout.h"
#include "core/add-offset/add_offset.h"
#include "image/find-section/find_section.h"
#include "process/attach/attach.h"
#include "process/read-qword/read_qword.h"
#include "reflect/scan-members/scan_members.h"
#include <map>

uint32_t g_m_fn;

void derive_func_layout() {
    uint32_t trva = 0, tsize = 0;
    find_section(".text", trva, tsize);
    std::map<uint32_t, int> votes;
    for (const Member& m : g_members) {
        if (m.rtti.find("BoundFuncDesc@V") == std::string::npos)
            continue;
        for (uint32_t o = 0x10; o < 0x100; o += 8) {
            uint64_t p = read_qword(m.addr + o);
            if (p >= g_base + trva && p < g_base + trva + tsize)
                votes[o]++;
        }
    }
    int top = 0;
    for (const auto& kv : votes)
        if (kv.second > top) {
            top = kv.second;
            g_m_fn = kv.first;
        }
    // the member function pointer is {code, this adjustment}
    add_offset("Reflection", "BoundFn", g_m_fn);
    add_offset("Reflection", "FuncAdjust", g_m_fn + sizeof(void*));
}
