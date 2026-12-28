#include "resolve/resolve-visual-engine/resolve_visual_engine.h"
#include "core/add-offset/add_offset.h"
#include "core/get-offset/get_offset.h"
#include "process/attach/attach.h"
#include "process/read-qword/read_qword.h"
#include "rtti/find-rtti-pointer/find_rtti_pointer.h"

void resolve_visual_engine() {
    uint64_t ve = read_qword(g_base + get_offset("VisualEngine", "Pointer"));
    uint32_t off = 0;
    if (!find_rtti_pointer(ve, ".?AVRenderView@Graphics@RBX@@", 0x2000, off))
        return;
    add_offset("VisualEngine", "RenderView", off);
    uint64_t rv = read_qword(ve + off);
    if (find_rtti_pointer(ve, ".?AVDataModel@RBX@@", 0x2000, off))
        add_offset("VisualEngine", "FakeDataModel", off);
    if (find_rtti_pointer(rv, ".?AVDeviceD3D11@Graphics@RBX@@", 0x400, off))
        add_offset("RenderView", "DeviceD3D11", off);
    if (find_rtti_pointer(rv, ".?AVVisualEngine@Graphics@RBX@@", 0x400, off))
        add_offset("RenderView", "VisualEngine", off);
}
