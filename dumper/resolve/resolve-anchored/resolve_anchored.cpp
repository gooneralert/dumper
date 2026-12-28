#include "resolve/resolve-anchored/resolve_anchored.h"
#include "core/add-offset/add_offset.h"
#include "core/get-offset/get_offset.h"
#include "instance/derive-instance-layout/derive_instance_layout.h"
#include "instance/index-instances/index_instances.h"
#include "process/read-bytes/read_bytes.h"
#include "process/read-qword/read_qword.h"
#include "process/read-rstr/read_rstr.h"
#include "reflect/derive-class-layout/derive_class_layout.h"
#include <set>
#include <string>
#include <vector>

void resolve_anchored() {
    auto players = g_inst.find("Players");
    uint64_t flags = get_offset("Primitive", "Flags");
    uint64_t pf = get_offset("BasePart", "Primitive");
    uint64_t lp = get_offset("Players", "LocalPlayer");
    uint64_t ch = get_offset("Player", "Character");
    if (players == g_inst.end() || players->second.empty() || !flags || !pf || !lp || !ch)
        return;
    static const char* const parts[] = { "Part", "MeshPart", "UnionOperation", "WedgePart", "CornerWedgePart", "TrussPart", "Seat", "VehicleSeat", "SpawnLocation" };
    std::set<std::string> names(std::begin(parts), std::end(parts));
    auto flag_of = [&](uint64_t inst, uint64_t& prim) {
        uint8_t f = 0;
        prim = read_qword(inst + pf);
        return prim > 0x10000 && read_bytes(prim + flags, &f, 1) ? (int)f : -1;
    };
    // the local character is simulated, so none of its parts is anchored
    uint64_t chr = read_qword(read_qword(players->second[0] + lp) + ch);
    std::set<uint64_t> mine;
    int own = 0;
    std::vector<uint64_t> queue = { chr };
    for (size_t h = 0; h < queue.size() && h < 2000 && chr; h++) {
        uint64_t a = queue[h];
        uint64_t prim = 0;
        if (names.count(read_rstr(read_qword(read_qword(a + g_i_cd) + g_cd_name)))) {
            int f = flag_of(a, prim);
            if (f >= 0) {
                mine.insert(prim);
                own |= f;
            }
        }
        uint64_t p = read_qword(a + g_i_children);
        uint64_t b = read_qword(p), e = read_qword(p + sizeof(void*));
        for (; b && b < e && e - b < 0x10000; b += g_i_stride)
            queue.push_back(read_qword(b));
    }
    if (mine.empty())
        return;
    int seen = 0, bits[8] = {};
    for (const char* k : parts) {
        auto it = g_inst.find(k);
        for (size_t i = 0; it != g_inst.end() && i < it->second.size(); i++) {
            uint64_t prim = 0;
            int f = flag_of(it->second[i], prim);
            if (f < 0 || mine.count(prim))
                continue;
            seen++;
            for (int b = 0; b < 8; b++)
                bits[b] += (f >> b) & 1;
        }
    }
    // the anchored bit is clear on every character part and set on most of the others
    int known = (int)(get_offset("PrimitiveFlags", "CanCollide") | get_offset("PrimitiveFlags", "CanTouch") | get_offset("PrimitiveFlags", "CanQuery"));
    int pick = 0, count = 0;
    for (int b = 0; b < 8; b++)
        if (!((own | known) >> b & 1) && bits[b] * 10 >= seen * 8 && seen) {
            pick = 1 << b;
            count++;
        }
    if (count == 1)
        add_offset("PrimitiveFlags", "Anchored", pick);
}
