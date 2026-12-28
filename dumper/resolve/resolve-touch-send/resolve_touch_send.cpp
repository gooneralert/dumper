#include "resolve/resolve-touch-send/resolve_touch_send.h"
#include "code/function-start/function_start.h"
#include "code/scan-lea-refs/scan_lea_refs.h"
#include "core/add-offset/add_offset.h"
#include "rtti/scan-vtables/scan_vtables.h"

void resolve_touch_send() {
    for (const auto& kv : g_vtables) {
        const std::string& n = kv.first;
        if (n.find("_Ref_count_obj_alloc3") == std::string::npos || n.find("DenseHashMap@USignalPair") == std::string::npos)
            continue;
        // the batch builder is the code that stores this control block vtable
        for (uint32_t vt : kv.second) {
            auto it = g_lea.find(vt);
            if (it == g_lea.end())
                continue;
            add_offset("TouchSend", "Make", function_start(it->second[0]));
            return;
        }
    }
}
