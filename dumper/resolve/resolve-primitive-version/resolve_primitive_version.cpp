#include "resolve/resolve-primitive-version/resolve_primitive_version.h"
#include "core/add-offset/add_offset.h"
#include "core/get-offset/get_offset.h"
#include "instance/index-instances/index_instances.h"
#include "process/read-bytes/read_bytes.h"
#include "process/read-qword/read_qword.h"
#include <vector>
#include <windows.h>

void resolve_primitive_version() {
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
            if (prims.size() >= 24)
                break;
        }
        if (prims.size() >= 24)
            break;
    }
    if (prims.size() < 8)
        return;
    // the version is one stamp copied into every primitive, and it advances on the ones the physics steps
    const uint32_t n = 0x80;
    std::vector<uint32_t> a(prims.size() * n), b(prims.size() * n);
    for (size_t i = 0; i < prims.size(); i++)
        if (!read_bytes(prims[i], &a[i * n], n * 4))
            return;
    Sleep(200);
    for (size_t i = 0; i < prims.size(); i++)
        if (!read_bytes(prims[i], &b[i * n], n * 4))
            return;
    uint32_t best = 0, bestn = 0, second = 0;
    for (uint32_t o = 0; o < n; o++) {
        uint32_t lo = ~0u, hi = 0;
        int up = 0;
        for (size_t i = 0; i < prims.size(); i++) {
            uint32_t x = a[i * n + o], y = b[i * n + o];
            if (y <= x || y - x >= 10000)
                continue;
            up++;
            if (y < lo)
                lo = y;
            if (y > hi)
                hi = y;
        }
        // the primitives the physics stepped carry the same stamp, a moved coordinate does not
        if (!up || hi - lo > 1000)
            continue;
        if ((uint32_t)up > bestn) {
            second = bestn;
            bestn = (uint32_t)up;
            best = o * 4;
        } else if ((uint32_t)up > second) {
            second = (uint32_t)up;
        }
    }
    if (bestn >= 2 && bestn > second)
        add_offset("Primitive", "Version", best);
}
