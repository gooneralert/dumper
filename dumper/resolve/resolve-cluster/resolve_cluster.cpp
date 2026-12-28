#include "resolve/resolve-cluster/resolve_cluster.h"
#include "core/add-offset/add_offset.h"
#include "core/get-offset/get_offset.h"
#include "instance/index-instances/index_instances.h"
#include "process/attach/attach.h"
#include "process/read-qword/read_qword.h"
#include "rtti/find-rtti-pointer-sub/find_rtti_pointer_sub.h"
#include "rtti/find-rtti-pointer/find_rtti_pointer.h"
#include "rtti/find-vtable/find_vtable.h"
#include "rtti/rtti-of/rtti_of.h"

void resolve_cluster() {
    auto parts = g_inst.find("Part");
    std::vector<uint32_t> main_vt = find_vtable(".?AVFastCluster@Graphics@RBX@@");
    if (parts == g_inst.end() || main_vt.empty())
        return;
    for (uint64_t part : parts->second) {
        // the part points at a sub-object of its cluster, the cluster itself starts a fixed distance below
        uint64_t node = read_qword(part + get_offset("BasePart", "ClusterNode"));
        uint64_t fc = 0;
        uint32_t co = 0;
        if (find_rtti_pointer(node, ".?AVInstancedCluster2@Graphics@RBX@@", 0x100, co))
            add_offset("PartCluster", "Cluster", co);
        for (uint32_t d = 8; d < 0x200 && node > 0x10000; d += 8)
            if (read_qword(node - d) == g_base + main_vt[0]) {
                add_offset("FastCluster", "Subobject", d);
                fc = node - d;
                break;
            }
        if (!fc)
            continue;
        for (uint32_t o = 8; o < 0x200; o += 8) {
            uint64_t b = read_qword(fc + o), e = read_qword(fc + o + sizeof(void*));
            const std::string* r = b > 0x10000 && e > b && (e - b) % sizeof(void*) == 0 ? rtti_of(read_qword(b)) : nullptr;
            if (!r || *r != ".?AVFastClusterEntity@Graphics@RBX@@")
                continue;
            add_offset("FastCluster", "EntityBegin", o);
            add_offset("FastCluster", "EntityEnd", o + sizeof(void*));
            uint64_t entity = read_qword(b);
            // the index array pointer is followed by its end
            uint64_t ia = get_offset("FastClusterEntity", "PrimitiveIndexArrayPtr");
            uint64_t ib = read_qword(entity + ia), ie = read_qword(entity + ia + sizeof(void*));
            if (ia && ib > 0x10000 && ie >= ib && ie - ib < 0x10000 && (ie - ib) % sizeof(uint32_t) == 0)
                add_offset("FastClusterEntity", "PrimitiveIndexArrayEnd", ia + sizeof(void*));
            uint32_t off = 0;
            if (find_rtti_pointer_sub(entity, "AVGeometryD3D11@Graphics@RBX@@", 0x200, 0, off))
                add_offset("FastClusterEntity", "MaterialPtr", off);
            if (find_rtti_pointer_sub(entity, "AVGeometryD3D11@Graphics@RBX@@", 0x200, 1, off))
                add_offset("FastClusterEntity", "DecalMaterialPtr", off);
            return;
        }
    }
}
