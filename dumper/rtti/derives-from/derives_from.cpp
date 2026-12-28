#include "rtti/derives-from/derives_from.h"
#include "image/load-image/load_image.h"
#include "process/attach/attach.h"
#include "process/read-qword/read_qword.h"
#include "rtti/scan-type-descriptors/scan_type_descriptors.h"

bool derives_from(uint64_t obj, const char* base) {
    uint64_t vt = read_qword(obj);
    if (vt < g_base + 8 || vt - g_base >= g_size)
        return false;
    const uint8_t* d = g_image.data();
    uint64_t col = *(const uint64_t*)(d + (vt - g_base) - 8);
    if (col < g_base || col - g_base + 0x14 >= g_size)
        return false;
    // locator +0x10 is the class hierarchy rva: count at +8, base class array rva at +0xc
    uint32_t chd = *(const uint32_t*)(d + (col - g_base) + 0x10);
    if (chd + 0x10 >= g_size)
        return false;
    uint32_t n = *(const uint32_t*)(d + chd + 8);
    uint32_t arr = *(const uint32_t*)(d + chd + 0xc);
    for (uint32_t i = 0; i < n && i < 64 && arr + i * 4 + 4 < g_size; i++) {
        uint32_t bcd = *(const uint32_t*)(d + arr + i * 4);
        if (bcd + 4 >= g_size)
            continue;
        auto it = g_tds.find(*(const uint32_t*)(d + bcd));
        if (it != g_tds.end() && it->second == base)
            return true;
    }
    return false;
}
