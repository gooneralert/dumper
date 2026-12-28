#include "code/scan-calls/scan_calls.h"
#include "image/find-section/find_section.h"
#include "image/load-image/load_image.h"

std::unordered_map<uint32_t, std::vector<uint32_t>> g_calls;

void scan_calls() {
    uint32_t rva = 0, size = 0;
    find_section(".text", rva, size);
    const uint8_t* d = g_image.data();
    for (uint32_t i = rva; i + 5 <= rva + size; i++) {
        if (d[i] != 0xE8)
            continue;
        int64_t t = (int64_t)i + 5 + *(const int32_t*)(d + i + 1);
        if (t >= rva && t < (int64_t)rva + size)
            g_calls[(uint32_t)t].push_back(i);
    }
}
