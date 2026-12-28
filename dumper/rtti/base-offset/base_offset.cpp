#include "rtti/base-offset/base_offset.h"
#include "image/load-image/load_image.h"
#include "process/attach/attach.h"
#include "rtti/scan-locators/scan_locators.h"
#include "rtti/scan-type-descriptors/scan_type_descriptors.h"

int64_t base_offset(const std::string& klass, const std::string& base) {
    const uint8_t* d = g_image.data();
    for (const auto& [col, td] : g_locators) {
        // only the locator of the primary vftable describes the complete object at offset 0
        if (*(const uint32_t*)(d + col + 4) != 0)
            continue;
        auto it = g_tds.find(td);
        if (it == g_tds.end() || it->second.size() < 4 || it->second.compare(4, std::string::npos, klass + "@@") != 0)
            continue;
        uint32_t chd = *(const uint32_t*)(d + col + 0x10);
        if (chd + 0x10 >= g_size)
            continue;
        uint32_t n = *(const uint32_t*)(d + chd + 8);
        uint32_t arr = *(const uint32_t*)(d + chd + 0xc);
        for (uint32_t i = 0; i < n && arr + i * 4 + 4 < g_size; i++) {
            uint32_t bcd = *(const uint32_t*)(d + arr + i * 4);
            if (bcd + 0xc >= g_size)
                continue;
            auto b = g_tds.find(*(const uint32_t*)(d + bcd));
            // base class descriptor: type descriptor +0, member displacement +8
            if (b != g_tds.end() && b->second.size() >= 4 && b->second.compare(4, std::string::npos, base + "@@") == 0)
                return *(const int32_t*)(d + bcd + 8);
        }
    }
    return -1;
}
