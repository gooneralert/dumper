#include "image/load-image/load_image.h"
#include "process/attach/attach.h"
#include "process/read-bytes/read_bytes.h"
#include <algorithm>

std::vector<uint8_t> g_image;

void load_image() {
    g_image.assign(g_size, 0);
    std::vector<bool> got(g_size / 0x1000);
    uint8_t buf[0x1000];
    // code pages turn readable once the game runs them, so keep every page that ever comes back
    for (int pass = 0; pass < 8; pass++) {
        for (uint32_t p = 0; p < g_size; p += 0x1000) {
            if (got[p >> 12] || !read_bytes(g_base + p, buf, 0x1000))
                continue;
            if (std::all_of(buf, buf + 0x1000, [](uint8_t b) { return !b; }))
                continue;
            memcpy(&g_image[p], buf, 0x1000);
            got[p >> 12] = true;
        }
        Sleep(150);
    }
}
