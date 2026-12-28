#include "resolve/resolve-vtables/resolve_vtables.h"
#include "core/add-offset/add_offset.h"
#include "rtti/find-vtable/find_vtable.h"

void resolve_vtables() {
    struct Row {
        const char* ns;
        const char* name;
        const char* rtti;
        size_t idx;
    };
    static const Row rows[] = {
        { "DeviceD3D11Gfx", "VTableRva", ".?AVDeviceD3D11@Graphics@RBX@@", 0 },
        { "DeviceContextD3D11", "VTableRva", ".?AVDeviceContextD3D11@Graphics@RBX@@", 0 },
        { "GeometryD3D11", "VTableRva", ".?AVGeometryD3D11@Graphics@RBX@@", 0 },
        { "FastCluster", "VTableRva", ".?AVFastCluster@Graphics@RBX@@", 0 },
        { "FastCluster", "SubVTableRva", ".?AVFastCluster@Graphics@RBX@@", 1 },
        { "FastClusterBinding", "VTableRva", ".?AVFastClusterBinding@Graphics@RBX@@", 0 },
        { "PartCluster", "VTableRva", ".?AVInstancedBinding2@Graphics@RBX@@", 0 },
        { "FastClusterEntity", "VTableRva", ".?AVFastClusterEntity@Graphics@RBX@@", 0 },
        { "PreRenderJob", "Vtable", ".?AVPreRenderJob@@", 0 },
        { "Reflection", "TupleCtrlVtable", ".?AV?$_Ref_count_obj2@UTuple@Reflection@RBX@@@std@@", 0 },
    };
    for (const Row& r : rows) {
        std::vector<uint32_t> v = find_vtable(r.rtti);
        if (v.size() > r.idx)
            add_offset(r.ns, r.name, v[r.idx]);
    }
}
