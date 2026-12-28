#include "resolve/resolve-bound-funcs/resolve_bound_funcs.h"
#include "core/add-offset/add_offset.h"
#include "process/attach/attach.h"
#include "process/read-qword/read_qword.h"
#include "reflect/derive-func-layout/derive_func_layout.h"
#include "reflect/find-bound-func/find_bound_func.h"

void resolve_bound_funcs() {
    uint64_t d = find_bound_func("Instance", "Destroy", "$$A6AXXZ");
    if (d)
        add_offset("Instance", "Destroy", read_qword(d + g_m_fn) - g_base);
    d = find_bound_func("WorldRoot", "Raycast", "LuaRaycastParams");
    if (d) {
        add_offset("WorldRoot", "RaycastBoundDesc", d - g_base);
        add_offset("WorldRoot", "RaycastBoundFn", g_m_fn);
    }
}
