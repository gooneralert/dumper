#include "rtti/find-rtti-pointer/find_rtti_pointer.h"
#include "process/attach/attach.h"
#include "process/read-qword/read_qword.h"
#include "rtti/scan-vtables/scan_vtables.h"

bool find_rtti_pointer(uint64_t obj, const char* rtti, uint32_t max, uint32_t& off) {
    for (uint32_t o = 0; o < max; o += 8) {
        uint64_t p = read_qword(obj + o);
        if (p < 0x10000 || p >= 0x00007FFFFFFFFFFF || (p >= g_base && p < g_base + g_size))
            continue;
        uint64_t vt = read_qword(p);
        if (vt < g_base || vt - g_base >= g_size)
            continue;
        auto it = g_vtable_names.find((uint32_t)(vt - g_base));
        if (it != g_vtable_names.end() && it->second == rtti) {
            off = o;
            return true;
        }
    }
    return false;
}
