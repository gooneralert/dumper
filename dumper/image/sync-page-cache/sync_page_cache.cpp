#include "image/sync-page-cache/sync_page_cache.h"
#include "image/find-section/find_section.h"
#include "image/load-image/load_image.h"
#include "process/attach/attach.h"
#include "process/query-version/query_version.h"
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <string>

void sync_page_cache() {
    uint32_t rva = 0, size = 0;
    find_section(".text", rva, size);
    std::string ver = query_version();
    char exe[MAX_PATH];
    GetModuleFileNameA(nullptr, exe, MAX_PATH);
    std::string path = std::string(exe) + ".pages";
    auto blank = [](const uint8_t* p) { return std::all_of(p, p + 0x1000, [](uint8_t b) { return !b; }); };
    // code pages of one client version never change, so pages seen in earlier runs fill the ones that are hidden now
    FILE* f = nullptr;
    if (!fopen_s(&f, path.c_str(), "rb")) {
        char magic[4];
        uint32_t n = 0, p = 0;
        static uint8_t buf[0x1000];
        if (fread(magic, 1, 4, f) == 4 && !memcmp(magic, "PGC1", 4) && fread(&n, 4, 1, f) == 1 && n == ver.size()) {
            std::string v(n, 0);
            if (fread(&v[0], 1, n, f) == n && v == ver)
                while (fread(&p, 4, 1, f) == 1 && fread(buf, 1, 0x1000, f) == 0x1000)
                    if (p >= rva && p + 0x1000 <= rva + size && blank(&g_image[p]))
                        memcpy(&g_image[p], buf, 0x1000);
        }
        fclose(f);
    }
    if (!fopen_s(&f, path.c_str(), "wb")) {
        uint32_t n = (uint32_t)ver.size();
        fwrite("PGC1", 1, 4, f);
        fwrite(&n, 4, 1, f);
        fwrite(ver.data(), 1, n, f);
        for (uint32_t p = rva; p + 0x1000 <= rva + size; p += 0x1000)
            if (!blank(&g_image[p])) {
                fwrite(&p, 4, 1, f);
                fwrite(&g_image[p], 1, 0x1000, f);
            }
        fclose(f);
    }
}
