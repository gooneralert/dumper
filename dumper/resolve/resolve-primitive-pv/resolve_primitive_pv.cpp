#include "resolve/resolve-primitive-pv/resolve_primitive_pv.h"
#include "core/add-offset/add_offset.h"
#include "core/get-offset/get_offset.h"
#include "instance/index-instances/index_instances.h"
#include "process/read-bytes/read_bytes.h"
#include "process/read-qword/read_qword.h"
#include <cstring>
#include <map>

void resolve_primitive_pv() {
    uint64_t cf = get_offset("Primitive", "CFrame");
    uint64_t pf = get_offset("BasePart", "Primitive");
    if (!cf || !pf)
        return;
    // a coordinate frame is the rotation followed by the position
    uint64_t size = get_offset("Primitive", "Position") - cf + 3 * sizeof(float);
    std::map<uint32_t, int> votes;
    int n = 0;
    for (const char* k : { "Part", "MeshPart" }) {
        auto it = g_inst.find(k);
        if (it == g_inst.end())
            continue;
        for (uint64_t part : it->second) {
            uint8_t buf[0x300];
            uint64_t prim = read_qword(part + pf);
            if (prim < 0x10000 || !read_bytes(prim, buf, sizeof(buf)))
                continue;
            n++;
            for (uint64_t o = cf + size; o + size <= sizeof(buf); o += 4)
                if (!memcmp(buf + o, buf + cf, size))
                    votes[(uint32_t)o]++;
        }
    }
    uint32_t alt = 0;
    int top = 0;
    for (const auto& kv : votes)
        if (kv.second > top) {
            top = kv.second;
            alt = kv.first;
        }
    if (top * 2 <= n)
        return;
    // the second frame keeps a copy of the first, the linear and the angular velocity sit between them
    add_offset("Primitive", "CFrameAlt", alt);
    if (alt == cf + size + 2 * 3 * sizeof(float)) {
        add_offset("Primitive", "AssemblyLinearVelocity", cf + size);
        add_offset("Primitive", "AssemblyAngularVelocity", cf + size + 3 * sizeof(float));
    }
}
