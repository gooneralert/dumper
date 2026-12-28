#include "resolve/resolve-task-scheduler/resolve_task_scheduler.h"
#include "core/add-offset/add_offset.h"
#include "image/find-section/find_section.h"
#include "image/load-image/load_image.h"
#include "process/attach/attach.h"
#include "process/read-bytes/read_bytes.h"
#include "process/read-qword/read_qword.h"
#include "process/read-rstr/read_rstr.h"
#include "rtti/derives-from/derives_from.h"
#include <cmath>
#include <map>
#include <memory>
#include <set>
#include <string>

void resolve_task_scheduler() {
    uint32_t rva = 0, size = 0;
    find_section(".data", rva, size);
    const uint8_t* img = g_image.data();
    const uint32_t stride = sizeof(std::shared_ptr<int>);
    for (uint32_t s = rva; s + 8 <= rva + size; s += 8) {
        uint64_t obj = *(const uint64_t*)(img + s);
        if (obj < 0x10000 || obj >= 0x00007FFFFFFFFFFF || (obj >= g_base && obj < g_base + g_size))
            continue;
        uint8_t buf[0x400];
        if (!read_bytes(obj, buf, sizeof(buf)))
            continue;
        // the scheduler keeps an array of shared_ptr<Job> as {begin, end}
        for (uint32_t o = 8; o + 16 <= sizeof(buf); o += 8) {
            uint64_t b = *(const uint64_t*)(buf + o), e = *(const uint64_t*)(buf + o + 8);
            if (b < 0x10000 || e <= b || (e - b) % stride || e - b < 5 * stride || e - b > 0x4000)
                continue;
            int ok = 0;
            for (uint32_t i = 0; i < 3; i++)
                if (derives_from(read_qword(b + i * stride), ".?AVJob@TaskScheduler@RBX@@"))
                    ok++;
            if (ok < 3)
                continue;
            add_offset("TaskScheduler", "Pointer", s);
            add_offset("TaskScheduler", "JobStart", o);
            add_offset("TaskScheduler", "JobEnd", o + sizeof(void*));
            // the job name is the identifier string that differs from job to job
            std::map<uint32_t, std::set<std::string>> names;
            for (uint64_t j = b; j < e; j += stride)
                for (uint32_t k = 0; k < 0x100; k += 8) {
                    std::string n = read_rstr(read_qword(j) + k);
                    bool ident = !n.empty();
                    for (char c : n)
                        ident = ident && (isalnum((unsigned char)c) || c == ' ' || c == '_');
                    if (ident)
                        names[k].insert(n);
                }
            size_t top = 0;
            uint32_t name_off = 0;
            for (const auto& kv : names)
                if (kv.second.size() > top) {
                    top = kv.second.size();
                    name_off = kv.first;
                }
            add_offset("TaskScheduler", "JobName", name_off);
            // the frame time limit is a double equal to 1 / fps, the cap is the highest fps among them
            double fastest = 0;
            uint32_t at = 0;
            for (uint32_t k = 0; k + 8 <= sizeof(buf); k += 8) {
                double v = *(const double*)(buf + k);
                if (!(v > 1e-4 && v < 0.1))
                    continue;
                double fps = 1.0 / v;
                if (fabs(fps - std::round(fps)) < 1e-6 && fps >= 20 && fps <= 2000 && fps > fastest) {
                    fastest = fps;
                    at = k;
                }
            }
            if (fastest) {
                add_offset("TaskScheduler", "MaxFps", at);
                add_offset("TaskScheduler", "MaxFPS", at);
            }
            return;
        }
    }
}
