#include "resolve/resolve-gfx/resolve_gfx.h"
#include "core/add-offset/add_offset.h"
#include "core/get-offset/get_offset.h"
#include "process/attach/attach.h"
#include "process/module-range/module_range.h"
#include "process/read-qword/read_qword.h"
#include "rtti/find-rtti-pointer/find_rtti_pointer.h"

void resolve_gfx() {
    uint64_t ve = read_qword(g_base + get_offset("VisualEngine", "Pointer"));
    uint64_t rv = read_qword(ve + get_offset("VisualEngine", "RenderView"));
    uint64_t gfx = read_qword(rv + get_offset("RenderView", "DeviceD3D11"));
    uint64_t dxb = 0, dxs = 0, d3b = 0, d3s = 0;
    module_range(L"dxgi.dll", dxb, dxs);
    module_range(L"d3d11.dll", d3b, d3s);
    // a com pointer is a pointer to an object whose vtable lives in the module
    auto com = [](uint64_t p, uint64_t b, uint64_t s) {
        uint64_t vt = p > 0x10000 ? read_qword(p) : 0;
        return vt >= b && vt < b + s;
    };
    uint32_t o = 0;
    for (o = 0; o < 0x400; o += 8)
        if (com(read_qword(gfx + o), dxb, dxs)) {
            add_offset("DeviceD3D11Gfx", "SwapChainPtr", o);
            break;
        }
    for (o = 0; o < 0x400; o += 8)
        if (com(read_qword(gfx + o), d3b, d3s)) {
            add_offset("DeviceD3D11Gfx", "DevicePtr", o);
            break;
        }
    if (!find_rtti_pointer(gfx, ".?AVDeviceContextD3D11@Graphics@RBX@@", 0x400, o))
        return;
    add_offset("DeviceD3D11Gfx", "ContextObj", o);
    uint64_t dcc = read_qword(gfx + o);
    // the wrapper keeps the same context pointer as the device object, d3d11 contexts have their vtable on the heap
    for (uint32_t k = 8; k < 0x100; k += 8) {
        uint64_t ctx = read_qword(dcc + k);
        if (ctx < 0x10000)
            continue;
        for (uint32_t g = 8; g < 0x400; g += 8)
            if (read_qword(gfx + g) == ctx) {
                add_offset("DeviceContextD3D11", "CtxPtr", k);
                add_offset("DeviceD3D11Gfx", "ContextPtr", g);
                return;
            }
    }
}
