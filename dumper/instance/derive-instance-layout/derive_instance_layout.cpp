#include "instance/derive-instance-layout/derive_instance_layout.h"
#include "core/add-offset/add_offset.h"
#include "core/get-offset/get_offset.h"
#include "process/attach/attach.h"
#include "process/read-qword/read_qword.h"
#include "process/read-rstr/read_rstr.h"
#include "reflect/scan-class-descriptors/scan_class_descriptors.h"
#include "rtti/find-rtti-pointer/find_rtti_pointer.h"
#include "rtti/rtti-of/rtti_of.h"
#include <memory>

uint32_t g_i_cd;
uint32_t g_i_children;
uint32_t g_i_stride;
uint64_t g_dm;
uint64_t g_ws;

void derive_instance_layout() {
    uint64_t fake = read_qword(g_base + get_offset("FakeDataModel", "Pointer"));
    g_dm = read_qword(fake + get_offset("FakeDataModel", "RealDataModel"));
    g_ws = read_qword(g_dm + get_offset("DataModel", "Workspace"));
    uint32_t o = 0;
    // class descriptors are static objects, so match them against the scanned set
    for (o = 8; o < 0x100; o += 8)
        if (g_class_set.count(read_qword(g_ws + o))) {
            g_i_cd = o;
            add_offset("Instance", "ClassDescriptor", o);
            break;
        }
    if (find_rtti_pointer(g_ws, ".?AVDataModel@RBX@@", 0x100, o))
        add_offset("Instance", "Parent", o);
    for (o = 8; o < 0x100; o += 8) {
        uint64_t p = read_qword(g_ws + o);
        bool hit = false;
        for (uint32_t k = 0; k < 0x20 && !hit; k += 8) {
            if (read_rstr(p + k) != "Workspace")
                continue;
            add_offset("Instance", "NameContainer", o);
            add_offset("Instance", "Name", k);
            hit = true;
        }
        if (hit)
            break;
    }
    uint32_t stride = sizeof(std::shared_ptr<int>);
    for (o = 8; o < 0x200; o += 8) {
        uint64_t p = read_qword(g_ws + o);
        if (p < 0x10000)
            continue;
        uint64_t b = read_qword(p), e = read_qword(p + sizeof(void*));
        if (e <= b || (e - b) % stride || (e - b) > 0x100000 || (e - b) < 3 * stride)
            continue;
        int ok = 0;
        for (uint32_t i = 0; i < 3; i++)
            if (g_class_set.count(read_qword(read_qword(b + i * stride) + g_i_cd)))
                ok++;
        if (ok < 3)
            continue;
        g_i_children = o;
        g_i_stride = stride;
        add_offset("Instance", "ChildrenStart", o);
        add_offset("Instance", "ChildrenEnd", sizeof(void*));
        add_offset("Instance", "ChildrenStride", stride);
        break;
    }
    for (o = 8; o < 0x100; o += 8)
        if (read_qword(g_ws + o) == g_ws) {
            add_offset("Instance", "This", o);
            break;
        }
    for (o = 8; o < 0x100; o += 8) {
        const std::string* r = rtti_of(read_qword(g_ws + o));
        if (r && r->rfind(".?AV?$_Ref_count", 0) == 0) {
            add_offset("Instance", "Ctrl", o);
            break;
        }
    }
}
