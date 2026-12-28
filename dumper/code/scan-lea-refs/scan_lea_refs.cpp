#include "code/scan-lea-refs/scan_lea_refs.h"
#include "image/find-section/find_section.h"
#include "image/load-image/load_image.h"
#include "process/attach/attach.h"

std::unordered_map<uint32_t, std::vector<uint32_t>> g_lea;

void scan_lea_refs() {
    uint32_t rva = 0, size = 0;
    find_section(".text", rva, size);
    const uint8_t* d = g_image.data();
    for (uint32_t i = rva; i + 7 <= rva + size; i++) {
        if ((d[i] != 0x48 && d[i] != 0x4C) || d[i + 1] != 0x8D || (d[i + 2] & 0xC7) != 0x05)
            continue;
        int64_t t = (int64_t)i + 7 + *(const int32_t*)(d + i + 3);
        if (t > 0 && t < g_size)
            g_lea[(uint32_t)t].push_back(i);
    }
}
