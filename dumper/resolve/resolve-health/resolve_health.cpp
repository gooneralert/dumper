#include "resolve/resolve-health/resolve_health.h"
#include "core/add-offset/add_offset.h"
#include "core/get-offset/get_offset.h"
#include "instance/index-instances/index_instances.h"
#include "process/read-bytes/read_bytes.h"
#include <cstring>
#include <map>
#include <set>

void resolve_health() {
    auto hums = g_inst.find("Humanoid");
    uint64_t mh = get_offset("Humanoid", "MaxHealth");
    if (hums == g_inst.end() || !mh)
        return;
    std::set<uint64_t> known;
    for (const Offset& o : g_offsets)
        if (o.ns == "Humanoid")
            known.insert(o.value);
    // a humanoid at full health holds MaxHealth in one more float that no other property owns
    std::map<uint32_t, int> votes;
    for (uint64_t hum : hums->second) {
        uint8_t buf[0x400];
        if (!read_bytes(hum, buf, sizeof(buf)))
            continue;
        float max, f;
        memcpy(&max, buf + mh, sizeof(max));
        for (uint32_t o = 0; o + sizeof(f) <= sizeof(buf); o += sizeof(f)) {
            memcpy(&f, buf + o, sizeof(f));
            if (f == max && max > 0 && !known.count(o))
                votes[o]++;
        }
    }
    int top = 0;
    uint32_t best = 0;
    for (const auto& kv : votes)
        if (kv.second > top) {
            top = kv.second;
            best = kv.first;
        }
    if (top)
        add_offset("Humanoid", "Health", best);
}
