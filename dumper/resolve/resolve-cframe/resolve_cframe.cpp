#include "resolve/resolve-cframe/resolve_cframe.h"
#include "core/add-offset/add_offset.h"
#include "core/get-offset/get_offset.h"

void resolve_cframe() {
    // rotation matrix of 9 floats, then the position
    const char* owners[] = { "Camera", "Primitive" };
    for (const char* ns : owners) {
        uint64_t cf = get_offset(ns, "CFrame");
        if (!cf)
            continue;
        add_offset(ns, "Rotation", cf);
        add_offset(ns, "Position", cf + 9 * sizeof(float));
    }
    // the orientation angles are computed from the same rotation matrix
    if (get_offset("Primitive", "CFrame"))
        add_offset("Primitive", "Orientation", get_offset("Primitive", "CFrame"));
}
