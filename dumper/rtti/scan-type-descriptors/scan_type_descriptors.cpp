#include "rtti/scan-type-descriptors/scan_type_descriptors.h"
#include "image/find-section/find_section.h"
#include "image/load-image/load_image.h"

std::unordered_map<uint32_t, std::string> g_tds;

void scan_type_descriptors() {
    uint32_t rva = 0, size = 0;
    find_section(".data", rva, size);
    const uint8_t* d = g_image.data();
    // type descriptor is {vftable, spare = 0, mangled name}
    for (uint32_t p = rva + 0x10; p + 8 < rva + size; p += 8) {
        if (d[p] != '.' || d[p + 1] != '?' || d[p + 2] != 'A' || (d[p + 3] != 'V' && d[p + 3] != 'U'))
            continue;
        if (*(const uint64_t*)(d + p - 8))
            continue;
        g_tds[p - 0x10] = (const char*)(d + p);
    }
}
