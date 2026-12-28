#include "data/find-cstring/find_cstring.h"
#include "image/find-section/find_section.h"
#include "image/load-image/load_image.h"
#include <cstring>

uint32_t find_cstring(const char* s, bool exact) {
    size_t n = strlen(s);
    uint32_t rva = 0, size = 0;
    find_section(".rdata", rva, size);
    const uint8_t* d = g_image.data();
    for (uint32_t i = rva + 1; i + n + 1 <= rva + size; i++)
        if (d[i - 1] == 0 && !memcmp(d + i, s, n) && (!exact || d[i + n] == 0))
            return i;
    return 0;
}
