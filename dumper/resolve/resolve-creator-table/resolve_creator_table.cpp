#include "resolve/resolve-creator-table/resolve_creator_table.h"
#include "core/add-offset/add_offset.h"
#include "image/find-section/find_section.h"
#include "image/load-image/load_image.h"
#include "process/attach/attach.h"
#include "process/read-bytes/read_bytes.h"
#include "process/read-qword/read_qword.h"
#include "reflect/derive-class-layout/derive_class_layout.h"
#include "reflect/scan-class-descriptors/scan_class_descriptors.h"
#include "rtti/rtti-of/rtti_of.h"
#include <string>
#include <unordered_set>
#include <vector>

void resolve_creator_table() {
    std::unordered_set<uint64_t> names;
    for (uint64_t cd : g_class_descs)
        names.insert(read_qword(cd + g_cd_name));
    uint32_t rva = 0, size = 0;
    find_section(".data", rva, size);
    const uint8_t* d = g_image.data();
    int best = 0;
    uint32_t at = 0;
    // header {begin, end} of an array of {class name, creator}
    for (uint32_t s = rva; s + 16 <= rva + size; s += 8) {
        uint64_t b = *(const uint64_t*)(d + s), e = *(const uint64_t*)(d + s + 8);
        if (b < 0x10000 || e <= b || (e - b) % 16 || e - b < 0x1000 || e - b > 0x80000 || (b >= g_base && b < g_base + g_size))
            continue;
        std::vector<uint8_t> buf(e - b);
        if (!read_bytes(b, buf.data(), buf.size()))
            continue;
        int hits = 0;
        for (size_t i = 0; i + 16 <= buf.size(); i += 16) {
            uint64_t name = *(const uint64_t*)&buf[i], creator = *(const uint64_t*)&buf[i + 8];
            const std::string* r = names.count(name) ? rtti_of(creator) : nullptr;
            if (r && r->rfind(".?AV?$Creator@", 0) == 0)
                hits++;
        }
        if (hits > best) {
            best = hits;
            at = s;
        }
    }
    if (best < 20)
        return;
    add_offset("Reflection", "CreatorTable", at);
    add_offset("Reflection", "TableStart", 0);
    add_offset("Reflection", "TableEnd", sizeof(void*));
    add_offset("Reflection", "TableStride", 2 * sizeof(void*));
    add_offset("Reflection", "EntryValue", sizeof(void*));
}
