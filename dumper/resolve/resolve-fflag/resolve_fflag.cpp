#include "resolve/resolve-fflag/resolve_fflag.h"
#include "core/add-offset/add_offset.h"
#include "data/find-cstring/find_cstring.h"
#include "image/find-section/find_section.h"
#include "image/load-image/load_image.h"
#include "process/attach/attach.h"

void resolve_fflag() {
    uint32_t s = find_cstring("RenderFastClusterOcclusionCulling", true);
    if (!s)
        return;
    uint32_t rva = 0, size = 0;
    find_section(".data", rva, size);
    // a flag is {value, pointer to its name}
    for (uint32_t p = rva; p + 8 <= rva + size; p += 8)
        if (*(const uint64_t*)(g_image.data() + p) == g_base + s) {
            add_offset("FFlag", "RenderFastClusterOcclusionCulling", p - sizeof(void*));
            return;
        }
}
