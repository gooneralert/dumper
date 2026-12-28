#include "resolve/resolve-dummynode/resolve_dummynode.h"
#include "code/scan-lea-refs/scan_lea_refs.h"
#include "core/add-offset/add_offset.h"
#include "image/find-section/find_section.h"
#include "image/load-image/load_image.h"
#include "process/attach/attach.h"

void resolve_dummynode() {
    // the empty hash node is a zeroed 32 byte object that the table code points at again and again
    uint32_t rrva = 0, rsize = 0;
    find_section(".rdata", rrva, rsize);
    uint32_t best = 0;
    size_t most = 0;
    for (const auto& kv : g_lea) {
        uint32_t t = kv.first;
        if ((t & 0xF) || t < rrva || t + 32 > rrva + rsize || kv.second.size() <= most)
            continue;
        bool zero = true;
        for (uint32_t i = 0; i < 32 && zero; i++)
            zero = g_image[t + i] == 0;
        if (zero) {
            best = t;
            most = kv.second.size();
        }
    }
    if (best)
        add_offset("LuauGlobal", "dummynode", best);
}
