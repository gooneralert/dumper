#include "rtti/scan-vtables/scan_vtables.h"
#include "image/find-section/find_section.h"
#include "image/load-image/load_image.h"
#include "process/attach/attach.h"
#include "rtti/scan-locators/scan_locators.h"
#include "rtti/scan-type-descriptors/scan_type_descriptors.h"

std::unordered_map<std::string, std::vector<uint32_t>> g_vtables;
std::unordered_map<uint32_t, std::string> g_vtable_names;

void scan_vtables() {
    const uint8_t* d = g_image.data();
    for (const char* sec : { ".rdata", ".data" }) {
        uint32_t rva = 0, size = 0;
        find_section(sec, rva, size);
        // the qword before a vtable is the absolute address of its locator
        for (uint32_t p = rva; p + 16 <= rva + size; p += 8) {
            uint64_t v = *(const uint64_t*)(d + p);
            if (v < g_base || v - g_base >= g_size)
                continue;
            auto col = g_locators.find((uint32_t)(v - g_base));
            if (col == g_locators.end())
                continue;
            uint64_t first = *(const uint64_t*)(d + p + 8);
            if (first < g_base || first - g_base >= g_size)
                continue;
            const std::string& name = g_tds[col->second];
            g_vtables[name].push_back(p + 8);
            g_vtable_names[p + 8] = name;
        }
    }
}
