#include "resolve/resolve-primitive-link/resolve_primitive_link.h"
#include "core/add-offset/add_offset.h"
#include "core/get-offset/get_offset.h"
#include "instance/index-instances/index_instances.h"
#include "process/read-qword/read_qword.h"
#include <map>
#include <vector>

void resolve_primitive_link() {
    uint64_t pf = get_offset("BasePart", "Primitive");
    if (!pf)
        return;
    std::vector<uint64_t> prims;
    for (const char* k : { "Part", "MeshPart" }) {
        auto it = g_inst.find(k);
        if (it == g_inst.end())
            continue;
        for (uint64_t part : it->second) {
            uint64_t p = read_qword(part + pf);
            if (p > 0x10000)
                prims.push_back(p);
            if (prims.size() >= 40)
                break;
        }
        if (prims.size() >= 40)
            break;
    }
    if (prims.size() < 12)
        return;
    const uint32_t n = 0x30;
    std::vector<uint64_t> buf(prims.size() * n);
    for (size_t i = 0; i < prims.size(); i++)
        for (uint32_t o = 0; o < n; o++)
            buf[i * n + o] = read_qword(prims[i] + o * 8);
    // the link is the pointer assemblies share, and a free part leaves it null
    uint32_t best = 0, bestn = 0, second = 0;
    for (uint32_t o = 4; o < n; o++) {
        std::map<uint64_t, int> c;
        int nulls = 0;
        for (size_t i = 0; i < prims.size(); i++) {
            uint64_t v = buf[i * n + o];
            if (!v)
                nulls++;
            else if (v > 0x10000)
                c[v]++;
        }
        int groups = 0;
        for (const auto& kv : c)
            if (kv.second >= 2)
                groups++;
        if (!nulls || groups < 2)
            continue;
        if ((uint32_t)groups > bestn) {
            second = bestn;
            bestn = (uint32_t)groups;
            best = o * 8;
        } else if ((uint32_t)groups > second) {
            second = (uint32_t)groups;
        }
    }
    if (bestn >= 3 && bestn > second)
        add_offset("Primitive", "Link", best);
}
