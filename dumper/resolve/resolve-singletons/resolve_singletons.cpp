#include "resolve/resolve-singletons/resolve_singletons.h"
#include "core/add-offset/add_offset.h"
#include "image/find-section/find_section.h"
#include "image/load-image/load_image.h"
#include "process/attach/attach.h"
#include "process/read-qword/read_qword.h"
#include "rtti/scan-vtables/scan_vtables.h"

void resolve_singletons() {
    uint32_t rva = 0, size = 0;
    find_section(".data", rva, size);
    bool ve = false, dm = false;
    for (uint32_t s = rva; s + 8 <= rva + size && !(ve && dm); s += 8) {
        uint64_t p = *(const uint64_t*)(g_image.data() + s);
        if (p < 0x10000 || p >= 0x00007FFFFFFFFFFF || (p >= g_base && p < g_base + g_size))
            continue;
        uint64_t vt = read_qword(p);
        if (vt < g_base || vt - g_base >= g_size)
            continue;
        auto it = g_vtable_names.find((uint32_t)(vt - g_base));
        if (it == g_vtable_names.end())
            continue;
        if (!ve && it->second == ".?AVVisualEngine@Graphics@RBX@@") {
            add_offset("VisualEngine", "Pointer", s);
            ve = true;
        }
        if (!dm && it->second == ".?AVDataModel@RBX@@") {
            add_offset("FakeDataModel", "Pointer", s);
            dm = true;
        }
    }
}
