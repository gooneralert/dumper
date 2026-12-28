#include "resolve/resolve-instances/resolve_instances.h"
#include "core/add-offset/add_offset.h"
#include "instance/index-instances/index_instances.h"
#include "rtti/find-rtti-pointer-sub/find_rtti_pointer_sub.h"
#include <map>

void resolve_instances() {
    struct Row {
        const char* ns;
        const char* field;
        const char* owner;
        const char* sub;
        uint32_t nth;
    };
    static const Row rows[] = {
        { "Workspace", "CurrentCamera", "Workspace", "AVCamera@RBX@@", 0 },
        { "Players", "LocalPlayer", "Players", "AVPlayer@RBX@@", 0 },
        { "Player", "LocalPlayer", "Players", "AVPlayer@RBX@@", 0 },
        { "Player", "Character", "Player", "AVModelInstance@RBX@@", 0 },
        { "Player", "ModelInstance", "Player", "AVModelInstance@RBX@@", 0 },
        { "BasePart", "Primitive", "Part", "AVPrimitive@RBX@@", 0 },
        { "BasePart", "ClusterNode", "Part", "AVFastCluster@Graphics@RBX@@", 0 },
        { "Humanoid", "HumanoidState", "Humanoid", "@HUMAN@RBX@@", 0 },
        { "Lighting", "Sky", "Lighting", "AVSky@RBX@@", 0 },
        { "Lighting", "Atmosphere", "Lighting", "AVAtmosphere@RBX@@", 0 },
        { "MouseService", "InputObject", "MouseService", "AVInputObject@RBX@@", 0 },
        { "MouseService", "InputObject2", "MouseService", "AVInputObject@RBX@@", 1 },
    };
    // a field can be empty on some instances, so the offset seen on most of them wins
    for (const Row& r : rows) {
        auto it = g_inst.find(r.owner);
        if (it == g_inst.end())
            continue;
        std::map<uint32_t, int> votes;
        for (uint64_t inst : it->second) {
            uint32_t off = 0;
            if (find_rtti_pointer_sub(inst, r.sub, 0x2000, r.nth, off))
                votes[off]++;
        }
        int top = 0;
        uint32_t best = 0;
        for (const auto& kv : votes)
            if (kv.second > top) {
                top = kv.second;
                best = kv.first;
            }
        if (top)
            add_offset(r.ns, r.field, best);
    }
}
