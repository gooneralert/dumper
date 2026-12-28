#include "rtti/find-vtable/find_vtable.h"
#include "rtti/scan-vtables/scan_vtables.h"

std::vector<uint32_t> find_vtable(const char* name) {
    auto it = g_vtables.find(name);
    if (it == g_vtables.end())
        return {};
    return it->second;
}
