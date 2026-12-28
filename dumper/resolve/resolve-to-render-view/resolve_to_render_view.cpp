#include "resolve/resolve-to-render-view/resolve_to_render_view.h"
#include "core/add-offset/add_offset.h"
#include "core/get-offset/get_offset.h"
#include "instance/derive-instance-layout/derive_instance_layout.h"
#include "process/attach/attach.h"
#include "process/read-qword/read_qword.h"

void resolve_to_render_view() {
    uint64_t ve = read_qword(g_base + get_offset("VisualEngine", "Pointer"));
    uint64_t rv = read_qword(ve + get_offset("VisualEngine", "RenderView"));
    if (!rv)
        return;
    // the data model reaches the render view through two small hops
    for (uint32_t a = 8; a < 0x800; a += 8) {
        uint64_t p = read_qword(g_dm + a);
        if (p < 0x10000)
            continue;
        for (uint32_t b = 0; b < 0x40; b += 8) {
            uint64_t q = read_qword(p + b);
            if (q < 0x10000)
                continue;
            for (uint32_t c = 0; c < 0x40; c += 8)
                if (read_qword(q + c) == rv) {
                    add_offset("DataModel", "ToRenderView1", a);
                    add_offset("DataModel", "ToRenderView2", b);
                    add_offset("DataModel", "ToRenderView3", c);
                    return;
                }
        }
    }
}
