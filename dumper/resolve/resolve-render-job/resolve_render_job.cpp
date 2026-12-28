#include "resolve/resolve-render-job/resolve_render_job.h"
#include "core/add-offset/add_offset.h"
#include "core/get-offset/get_offset.h"
#include "instance/derive-instance-layout/derive_instance_layout.h"
#include "process/attach/attach.h"
#include "process/read-bytes/read_bytes.h"
#include "process/read-qword/read_qword.h"
#include "process/read-rstr/read_rstr.h"
#include <cstring>
#include <memory>
#include <windows.h>

void resolve_render_job() {
    uint64_t ts = read_qword(g_base + get_offset("TaskScheduler", "Pointer"));
    uint64_t b = read_qword(ts + get_offset("TaskScheduler", "JobStart"));
    uint64_t e = read_qword(ts + get_offset("TaskScheduler", "JobEnd"));
    uint64_t real = get_offset("FakeDataModel", "RealDataModel");
    uint64_t ve = read_qword(g_base + get_offset("VisualEngine", "Pointer"));
    uint64_t rv = read_qword(ve + get_offset("VisualEngine", "RenderView"));
    for (; b && b < e; b += sizeof(std::shared_ptr<int>)) {
        uint64_t job = read_qword(b);
        if (read_rstr(job + get_offset("TaskScheduler", "JobName")) != "RenderJob")
            continue;
        uint8_t buf[0x400];
        if (!read_bytes(job, buf, sizeof(buf)))
            return;
        bool fake = false, view = false, dm = false;
        for (uint32_t o = 8; o + 8 <= sizeof(buf); o += 8) {
            uint64_t v;
            memcpy(&v, buf + o, 8);
            if (v < 0x10000)
                continue;
            // the fake data model is the pointer whose real data model slot holds the data model
            if (!fake && read_qword(v + real) == g_dm) {
                add_offset("RenderJob", "FakeDataModel", o);
                fake = true;
            } else if (!dm && v == g_dm) {
                add_offset("RenderJob", "RealDataModel", o);
                dm = true;
            } else if (!view && v == rv) {
                add_offset("RenderJob", "RenderView", o);
                view = true;
            }
        }
        // the frame time is a double that changes every frame and is never zero, the cap before it stays put
        const int n = 8;
        double s[n][sizeof(buf) / 8];
        for (int k = 0; k < n; k++) {
            if (!read_bytes(job, s[k], sizeof(buf)))
                return;
            Sleep(30);
        }
        for (uint32_t i = 2; i < sizeof(buf) / 8; i++) {
            bool live = true, moved = false, cap = true;
            for (int k = 0; k < n; k++) {
                live &= s[k][i] > 0 && s[k][i] <= 0.25;
                moved |= s[k][i] != s[0][i];
                cap &= s[k][i - 1] == s[0][i - 1] && s[k][i - 1] > 0 && s[k][i - 1] <= 1;
            }
            if (live && moved && cap) {
                add_offset("RenderJob", "FrameDtAlt", (i - 1) * 8);
                add_offset("RenderJob", "FrameDt", i * 8);
                break;
            }
        }
        return;
    }
}
