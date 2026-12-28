#include "resolve/resolve-humanoid/resolve_humanoid.h"
#include "core/add-offset/add_offset.h"
#include "core/get-offset/get_offset.h"
#include "instance/derive-instance-layout/derive_instance_layout.h"
#include "instance/index-instances/index_instances.h"
#include "process/read-qword/read_qword.h"
#include "process/read-rstr/read_rstr.h"
#include <map>

void resolve_humanoid() {
    auto hums = g_inst.find("Humanoid");
    if (hums == g_inst.end())
        return;
    uint64_t parent = get_offset("Instance", "Parent");
    uint64_t nc = get_offset("Instance", "NameContainer");
    uint64_t name = get_offset("Instance", "Name");
    // the root part is the character child named HumanoidRootPart, the humanoid holds a pointer to it
    std::map<uint32_t, int> votes;
    for (uint64_t hum : hums->second) {
        uint64_t model = read_qword(hum + parent);
        uint64_t p = read_qword(model + g_i_children);
        uint64_t b = read_qword(p), e = read_qword(p + sizeof(void*));
        for (; b && b < e && e - b < 0x10000; b += g_i_stride) {
            uint64_t child = read_qword(b);
            if (read_rstr(read_qword(child + nc) + name) != "HumanoidRootPart")
                continue;
            for (uint32_t o = 8; o < 0x1000; o += 8)
                if (read_qword(hum + o) == child)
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
        add_offset("Humanoid", "HumanoidRootPart", best);
}
