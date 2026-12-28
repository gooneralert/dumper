#include "resolve/resolve-vbptr/resolve_vbptr.h"
#include "core/add-offset/add_offset.h"
#include "instance/derive-instance-layout/derive_instance_layout.h"
#include "process/attach/attach.h"
#include "process/read-bytes/read_bytes.h"
#include "process/read-qword/read_qword.h"

void resolve_vbptr() {
    // the vbptr of the primary base points at a table whose first entry is minus its own offset
    uint32_t at = 0;
    int hit = 0;
    for (uint32_t f = 8; f < 0x400; f += 8) {
        uint64_t table = read_qword(g_ws + f);
        int32_t first = 0;
        if (table >= g_base && table < g_base + g_size && read_bytes(table, &first, sizeof(first)) && first == -(int32_t)f) {
            at = f;
            hit++;
        }
    }
    if (hit == 1)
        add_offset("WorldRoot", "VbPtr", at);
}
