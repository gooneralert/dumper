#include "resolve/resolve-walk-speed-check/resolve_walk_speed_check.h"
#include "core/add-offset/add_offset.h"
#include "core/get-offset/get_offset.h"
#include "instance/index-instances/index_instances.h"
#include "process/read-bytes/read_bytes.h"
#include <cstring>
#include <map>

void resolve_walk_speed_check() {
    auto hums = g_inst.find("Humanoid");
    uint64_t ws = get_offset("Humanoid", "WalkSpeed");
    if (hums == g_inst.end() || !ws)
        return;
    // the humanoid keeps a second copy of the walk speed to catch writes to the first
    std::map<uint32_t, size_t> votes;
    uint8_t buf[0x1000];
    for (uint64_t hum : hums->second) {
        if (!read_bytes(hum, buf, sizeof(buf)))
            continue;
        for (uint32_t o = 0; o + 4 <= sizeof(buf); o += 4)
            if (o != ws && !memcmp(buf + o, buf + ws, 4))
                votes[o]++;
    }
    uint32_t at = 0;
    int n = 0;
    for (const auto& kv : votes)
        if (kv.second == hums->second.size()) {
            at = kv.first;
            n++;
        }
    if (n != 1)
        return;
    add_offset("Humanoid", "WalkspeedCheck", at);
    add_offset("Humanoid", "WalkSpeedCheck", at);
}
