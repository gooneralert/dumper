#include "resolve/resolve-world/resolve_world.h"
#include "core/add-offset/add_offset.h"
#include "instance/derive-instance-layout/derive_instance_layout.h"
#include "process/read-bytes/read_bytes.h"
#include "process/read-qword/read_qword.h"
#include "rtti/rtti-of/rtti_of.h"
#include <cstring>

void resolve_world() {
    // the world is the object under the workspace that keeps a vector of every primitive
    for (uint32_t f = 8; f < 0x1000; f += 8) {
        uint64_t w = read_qword(g_ws + f);
        uint8_t buf[0x400];
        if (w < 0x10000 || w >= 0x00007FFFFFFFFFFF || !read_bytes(w, buf, sizeof(buf)))
            continue;
        for (uint32_t g = 0; g + 3 * sizeof(void*) <= sizeof(buf); g += 8) {
            uint64_t b, e, c;
            memcpy(&b, buf + g, 8);
            memcpy(&e, buf + g + 8, 8);
            memcpy(&c, buf + g + 16, 8);
            if (b < 0x10000 || e <= b || c < e || (e - b) % sizeof(void*) || e - b > 0x1000000)
                continue;
            const std::string* r = rtti_of(read_qword(b));
            if (r && *r == ".?AVPrimitive@RBX@@") {
                add_offset("Workspace", "World", f);
                add_offset("World", "Primitives", g);
                return;
            }
        }
    }
}
