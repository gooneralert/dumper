#include "rtti/scan-locators/scan_locators.h"
#include "image/find-section/find_section.h"
#include "image/load-image/load_image.h"
#include "rtti/scan-type-descriptors/scan_type_descriptors.h"

std::unordered_map<uint32_t, uint32_t> g_locators;

void scan_locators() {
    const uint8_t* d = g_image.data();
    for (const char* sec : { ".rdata", ".data" }) {
        uint32_t rva = 0, size = 0;
        find_section(sec, rva, size);
        // locator: signature +0, type descriptor rva +0xc, own rva +0x14
        for (uint32_t p = rva + 0xc; p + 12 <= rva + size; p += 4) {
            uint32_t col = p - 0xc;
            uint32_t td = *(const uint32_t*)(d + p);
            if (!g_tds.count(td))
                continue;
            if (*(const uint32_t*)(d + col) > 1 || *(const uint32_t*)(d + col + 0x14) != col)
                continue;
            g_locators[col] = td;
        }
    }
}
