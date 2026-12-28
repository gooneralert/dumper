#include "resolve/resolve-humanoid-state/resolve_humanoid_state.h"
#include "core/add-offset/add_offset.h"
#include "core/get-offset/get_offset.h"
#include "instance/index-instances/index_instances.h"
#include "process/read-bytes/read_bytes.h"
#include "process/read-qword/read_qword.h"
#include "reflect/index-props/index_props.h"
#include <cstring>
#include <map>

void resolve_humanoid_state() {
    auto hums = g_inst.find("Humanoid");
    auto st = g_props.find("Humanoid.NetworkHumanoidState");
    uint64_t sp = get_offset("Humanoid", "HumanoidState");
    if (hums == g_inst.end() || st == g_props.end() || !st->second.ok || !sp)
        return;
    // the state object keeps the state type, the same number the humanoid replicates
    std::map<uint32_t, int> votes;
    int used = 0, known = 0;
    for (uint64_t hum : hums->second) {
        int32_t type = 0;
        uint8_t buf[0x80];
        uint64_t state = read_qword(hum + sp);
        if (!read_bytes(hum + st->second.off, &type, sizeof(type)) || state < 0x10000 || !read_bytes(state, buf, sizeof(buf)))
            continue;
        used++;
        known += type != 0;
        for (uint32_t o = 0; o + sizeof(type) <= sizeof(buf); o += sizeof(type)) {
            int32_t v;
            memcpy(&v, buf + o, sizeof(v));
            if (v == type)
                votes[o]++;
        }
    }
    uint32_t at = 0;
    int hit = 0;
    for (const auto& kv : votes)
        if (kv.second == used) {
            at = kv.first;
            hit++;
        }
    if (known && hit == 1)
        add_offset("Humanoid", "HumanoidStateID", at);
}
