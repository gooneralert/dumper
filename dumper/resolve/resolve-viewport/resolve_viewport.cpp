#include "resolve/resolve-viewport/resolve_viewport.h"
#include "core/add-offset/add_offset.h"
#include "core/get-offset/get_offset.h"
#include "instance/derive-instance-layout/derive_instance_layout.h"
#include "process/attach/attach.h"
#include "process/read-bytes/read_bytes.h"
#include "process/read-qword/read_qword.h"
#include <cmath>
#include <cstring>

void resolve_viewport() {
    struct Win { DWORD pid; LONG w, h; } win = { GetProcessId(g_proc), 0, 0 };
    SetProcessDPIAware();
    EnumWindows([](HWND hw, LPARAM lp) -> BOOL {
        Win* w = (Win*)lp;
        DWORD pid = 0;
        RECT r;
        GetWindowThreadProcessId(hw, &pid);
        if (pid == w->pid && IsWindowVisible(hw) && GetClientRect(hw, &r) && r.right * r.bottom > w->w * w->h) {
            w->w = r.right;
            w->h = r.bottom;
        }
        return TRUE;
    }, (LPARAM)&win);
    if (!win.w)
        return;
    float sz[2] = { (float)win.w, (float)win.h };
    uint64_t ve = read_qword(g_base + get_offset("VisualEngine", "Pointer"));
    uint64_t cam = read_qword(g_ws + get_offset("Workspace", "CurrentCamera"));
    uint8_t eng[0x1000], cm[0x400];
    if (!read_bytes(ve, eng, sizeof(eng)) || !read_bytes(cam, cm, sizeof(cm)))
        return;
    float f[2];
    for (uint32_t o = 0; o + 8 <= sizeof(eng); o += 4) {
        memcpy(f, eng + o, 8);
        if (f[0] == sz[0] && f[1] == sz[1]) {
            add_offset("VisualEngine", "Dimensions", o);
            break;
        }
    }
    int16_t s16[2] = { (int16_t)win.w, (int16_t)win.h };
    int16_t v[2];
    for (uint32_t o = 0; o + 4 <= sizeof(cm); o += 2) {
        memcpy(v, cm + o, 4);
        if (v[0] == s16[0] && v[1] == s16[1]) {
            add_offset("Camera", "Viewport", o);
            add_offset("Camera", "ViewportInt16", o);
            break;
        }
    }
    for (uint32_t o = 0; o + 8 <= sizeof(cm); o += 4) {
        memcpy(f, cm + o, 8);
        if (f[0] == sz[0] && f[1] == sz[1]) {
            add_offset("Camera", "ViewportSize", o);
            break;
        }
    }
    // the view matrix sends a point 10 units ahead of the camera to the screen centre with w = 10
    float cf[12];
    memcpy(cf, cm + get_offset("Camera", "CFrame"), sizeof(cf));
    float p[3];
    for (int i = 0; i < 3; i++)
        p[i] = cf[9 + i] - cf[i * 3 + 2] * 10.f;
    float m[16];
    for (uint32_t o = 0; o + sizeof(m) <= sizeof(eng); o += 4) {
        memcpy(m, eng + o, sizeof(m));
        float w = m[12] * p[0] + m[13] * p[1] + m[14] * p[2] + m[15];
        float x = m[0] * p[0] + m[1] * p[1] + m[2] * p[2] + m[3];
        float y = m[4] * p[0] + m[5] * p[1] + m[6] * p[2] + m[7];
        if (fabsf(w - 10.f) < 0.01f && fabsf(x / w) < 0.001f && fabsf(y / w) < 0.001f) {
            add_offset("VisualEngine", "ViewMatrix", o);
            break;
        }
    }
}
