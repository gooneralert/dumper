#include "resolve/resolve-flags/resolve_flags.h"
#include "core/add-offset/add_offset.h"
#include "reflect/index-props/index_props.h"

void resolve_flags() {
    static const char* const names[] = { "Anchored", "CanCollide", "CanTouch", "CanQuery" };
    for (const char* n : names) {
        auto it = g_props.find(std::string("BasePart.") + n);
        if (it == g_props.end() || !it->second.chain || !it->second.mask)
            continue;
        add_offset("PrimitiveFlags", n, it->second.mask);
        add_offset("Primitive", "Flags", it->second.off2);
        add_offset("Primitive", "PrimitiveFlags", it->second.off2);
    }
}
