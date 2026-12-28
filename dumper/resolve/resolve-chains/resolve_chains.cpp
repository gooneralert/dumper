#include "resolve/resolve-chains/resolve_chains.h"
#include "core/add-offset/add_offset.h"
#include "reflect/index-props/index_props.h"

void resolve_chains() {
    struct Row {
        const char* klass;
        const char* prop;
        const char* ns1;
        const char* f1;
        const char* ns2;
        const char* f2;
    };
    static const Row rows[] = {
        { "Workspace", "Gravity", "Workspace", "World", "World", "Gravity" },
        { "Workspace", "FallenPartsDestroyHeight", "Workspace", "World", "World", "FallenPartsDestroyHeight" },
        { "BasePart", "Size", "BasePart", "Primitive", "Primitive", "Size" },
        { "BasePart", "CFrame", "BasePart", "Primitive", "Primitive", "CFrame" },
        { "BasePart", "Position", "BasePart", "Primitive", "Primitive", "Position" },
    };
    for (const Row& r : rows) {
        auto it = g_props.find(std::string(r.klass) + "." + r.prop);
        if (it == g_props.end() || !it->second.chain)
            continue;
        add_offset(r.ns1, r.f1, it->second.off1);
        add_offset(r.ns2, r.f2, it->second.off2);
    }
}
