#include "resolve/resolve-default-arena/resolve_default_arena.h"
#include "core/add-offset/add_offset.h"
#include "image/find-section/find_section.h"
#include "image/load-image/load_image.h"
#include "process/attach/attach.h"
#include "rtti/find-vtable/find_vtable.h"
#include <vector>

void resolve_default_arena() {
    std::vector<uint32_t> vt = find_vtable(".?AUDefault@?1??getDefaultArena@Arena@RSL@@SAAEAV23@XZ@");
    uint32_t rva = 0, size = 0;
    find_section(".data", rva, size);
    // the arena is a static object that starts with that vtable
    for (uint32_t s = rva; !vt.empty() && s + 8 <= rva + size; s += 8)
        if (*(const uint64_t*)&g_image[s] == g_base + vt[0]) {
            add_offset("Alloc", "DefaultArena", s);
            return;
        }
}
