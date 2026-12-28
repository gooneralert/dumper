#include "rtti/rtti-of/rtti_of.h"
#include "process/attach/attach.h"
#include "process/read-qword/read_qword.h"
#include "rtti/scan-vtables/scan_vtables.h"

const std::string* rtti_of(uint64_t obj) {
    uint64_t vt = read_qword(obj);
    if (vt < g_base || vt - g_base >= g_size)
        return nullptr;
    auto it = g_vtable_names.find((uint32_t)(vt - g_base));
    return it == g_vtable_names.end() ? nullptr : &it->second;
}
