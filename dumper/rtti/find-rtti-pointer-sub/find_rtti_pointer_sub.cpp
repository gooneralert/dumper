#include "rtti/find-rtti-pointer-sub/find_rtti_pointer_sub.h"
#include "process/attach/attach.h"
#include "process/read-qword/read_qword.h"
#include "rtti/rtti-of/rtti_of.h"

bool find_rtti_pointer_sub(uint64_t obj, const char* sub, uint32_t max, uint32_t nth, uint32_t& off) {
    for (uint32_t o = 0; o < max; o += 8) {
        uint64_t p = read_qword(obj + o);
        if (p < 0x10000 || p >= 0x00007FFFFFFFFFFF || (p >= g_base && p < g_base + g_size))
            continue;
        const std::string* r = rtti_of(p);
        if (!r || r->find(sub) == std::string::npos)
            continue;
        if (nth--)
            continue;
        off = o;
        return true;
    }
    return false;
}
