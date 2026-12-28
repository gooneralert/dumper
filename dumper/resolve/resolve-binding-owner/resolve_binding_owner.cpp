#include "resolve/resolve-binding-owner/resolve_binding_owner.h"
#include "core/add-offset/add_offset.h"
#include "core/get-offset/get_offset.h"
#include "process/attach/attach.h"
#include "process/read-bytes/read_bytes.h"
#include "process/read-qword/read_qword.h"
#include "rtti/rtti-of/rtti_of.h"
#include <algorithm>
#include <map>
#include <string>
#include <vector>

void resolve_binding_owner() {
    uint64_t vt = get_offset("FastClusterBinding", "VTableRva");
    if (!vt)
        return;
    // a binding is an object that starts with its vtable, its owner is the field that points at a fast cluster
    std::map<uint32_t, int> votes;
    std::vector<uint64_t> buf(0x80000);
    MEMORY_BASIC_INFORMATION mbi{};
    for (uint64_t a = 0x10000; a < 0x00007FFFFFFFFFFF && VirtualQueryEx(g_proc, (LPCVOID)a, &mbi, sizeof(mbi)) == sizeof(mbi); a = (uint64_t)mbi.BaseAddress + mbi.RegionSize) {
        if (mbi.State != MEM_COMMIT || mbi.Type == MEM_IMAGE || (mbi.Protect & (PAGE_GUARD | PAGE_NOACCESS)) || !(mbi.Protect & (PAGE_READWRITE | PAGE_WRITECOPY)))
            continue;
        for (uint64_t o = 0; o < mbi.RegionSize; o += buf.size() * 8) {
            size_t bytes = (size_t)std::min<uint64_t>(buf.size() * 8, mbi.RegionSize - o);
            if (!read_bytes((uint64_t)mbi.BaseAddress + o, buf.data(), bytes))
                continue;
            for (size_t i = 0; i < bytes / 8; i++) {
                if (buf[i] != g_base + vt)
                    continue;
                uint64_t obj = (uint64_t)mbi.BaseAddress + o + i * 8;
                for (uint32_t f = 8; f < 0x100; f += 8) {
                    const std::string* r = rtti_of(read_qword(obj + f));
                    if (r && *r == ".?AVFastCluster@Graphics@RBX@@")
                        votes[f]++;
                }
            }
        }
    }
    int top = 0;
    uint32_t best = 0;
    for (const auto& kv : votes)
        if (kv.second > top) {
            top = kv.second;
            best = kv.first;
        }
    if (top)
        add_offset("FastClusterBinding", "Owner", best);
}
