#include "resolve/resolve-instance-new/resolve_instance_new.h"
#include "core/add-offset/add_offset.h"
#include "data/find-cstring/find_cstring.h"
#include "image/find-section/find_section.h"
#include "image/load-image/load_image.h"
#include "process/attach/attach.h"
#include <cstring>

void resolve_instance_new() {
    uint32_t s = find_cstring("fromExisting", true);
    if (!s)
        return;
    const uint8_t* d = g_image.data();
    // lua library entries are {name, function}
    for (const char* sec : { ".rdata", ".data" }) {
        uint32_t rva = 0, size = 0;
        find_section(sec, rva, size);
        for (uint32_t p = rva + 16; p + 16 <= rva + size; p += 8) {
            if (*(const uint64_t*)(d + p) != g_base + s)
                continue;
            uint64_t prev = *(const uint64_t*)(d + p - 16);
            if (prev < g_base || prev - g_base >= g_size || strcmp((const char*)(d + (prev - g_base)), "new"))
                continue;
            add_offset("Instance", "New", *(const uint64_t*)(d + p - 8) - g_base);
            add_offset("Instance", "FromExisting", *(const uint64_t*)(d + p + 8) - g_base);
            return;
        }
    }
}
