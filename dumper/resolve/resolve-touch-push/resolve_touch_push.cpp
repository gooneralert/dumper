#include "resolve/resolve-touch-push/resolve_touch_push.h"
#include "code/find-bytes/find_bytes.h"
#include "code/function-start/function_start.h"
#include "core/add-offset/add_offset.h"
#include "core/get-offset/get_offset.h"
#include "image/load-image/load_image.h"
#include <cstring>

void resolve_touch_push() {
    uint64_t make = get_offset("TouchSend", "Make");
    if (!make)
        return;
    // replicator closure: mov r8,[rax+peer]; mov rax,[r8+replicators]; mov rbx,[rax+rdx*8]
    const uint8_t addref[] = { 0xF0, 0xFF, 0x40, 0x08 };
    const uint8_t* d = g_image.data();
    for (uint32_t site : find_bytes("4C 8B 80 ?? ?? ?? ?? 49 8B 80 ?? ?? ?? ?? 48 8B 1C D0")) {
        if (site < make || site > make + 0x4000)
            continue;
        // the closure that queues the batch also takes a reference on its control block
        uint32_t fn = function_start(site);
        for (uint32_t i = fn; i < fn + 0x100; i++)
            if (!memcmp(d + i, addref, sizeof(addref))) {
                add_offset("TouchSend", "Push", fn);
                add_offset("TouchSend", "Peer", *(const uint32_t*)(d + site + 3));
                add_offset("TouchSend", "Replicators", *(const uint32_t*)(d + site + 10));
                return;
            }
    }
}
