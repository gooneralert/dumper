#include "resolve/resolve-set-parent/resolve_set_parent.h"
#include "code/function-start/function_start.h"
#include "code/scan-calls/scan_calls.h"
#include "code/scan-lea-refs/scan_lea_refs.h"
#include "core/add-offset/add_offset.h"
#include "data/find-cstring/find_cstring.h"
#include "image/load-image/load_image.h"
#include <cstring>

void resolve_set_parent() {
    uint32_t s = find_cstring("Something unexpectedly tried to set the parent of", false);
    auto refs = g_lea.find(s);
    if (!s || refs == g_lea.end())
        return;
    // the string sits in a function whose only caller is the reparent core
    auto c1 = g_calls.find(function_start(refs->second[0]));
    if (c1 == g_calls.end())
        return;
    auto cs = g_calls.find(function_start(c1->second[0]));
    if (cs == g_calls.end())
        return;
    // two argument wrapper: xor r9d,r9d; xor r8d,r8d; mov rdx,[rdx]; call core
    static const uint8_t shape[] = { 0x45, 0x33, 0xC9, 0x45, 0x33, 0xC0, 0x48, 0x8B, 0x12 };
    for (uint32_t site : cs->second)
        if (!memcmp(g_image.data() + site - sizeof(shape), shape, sizeof(shape))) {
            add_offset("Instance", "SetParent", function_start(site));
            return;
        }
}
