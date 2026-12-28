#include "resolve/resolve-variant/resolve_variant.h"
#include "core/add-offset/add_offset.h"
#include "image/find-section/find_section.h"
#include "image/load-image/load_image.h"
#include "process/attach/attach.h"
#include "process/read-bytes/read_bytes.h"
#include "rtti/find-vtable/find_vtable.h"
#include <algorithm>
#include <map>
#include <string>
#include <vector>

void resolve_variant() {
    struct Row {
        const char* name;
        const char* rtti;
        bool type;
    };
    static const Row rows[] = {
        { "Bool", ".?AV?$TType@_N$0A@@Reflection@RBX@@", true },
        { "Double", ".?AV?$TType@N$0A@@Reflection@RBX@@", true },
        { "String", ".?AV?$TType@V?$basic_string@DU?$char_traits@D@std@@V?$allocator@D@2@@std@@$0A@@Reflection@RBX@@", true },
        { "Instance", ".?AV?$TType@V?$shared_ptr@VInstance@RBX@@@std@@$0A@@Reflection@RBX@@", true },
        { "Vector3", ".?AV?$TType@VVector3@RBX@@$0A@@Reflection@RBX@@", true },
        { "Float", ".?AV?$TType@M$0A@@Reflection@RBX@@", false },
        { "Int", ".?AV?$TType@H$0A@@Reflection@RBX@@", false },
        { "Vector2", ".?AV?$TType@VVector2@RBX@@$0A@@Reflection@RBX@@", false },
        { "Color3", ".?AV?$TType@VColor3@RBX@@$0A@@Reflection@RBX@@", false },
        { "UDim2", ".?AV?$TType@VUDim2@RBX@@$0A@@Reflection@RBX@@", false },
        { "CFrame", ".?AV?$TType@VCoordinateFrame@RBX@@$0A@@Reflection@RBX@@", false },
    };
    const size_t n = sizeof(rows) / sizeof(rows[0]);
    uint32_t drva = 0, dsize = 0;
    find_section(".data", drva, dsize);
    // each TType is a singleton in .data
    std::map<uint64_t, size_t> at;
    for (size_t k = 0; k < n; k++)
        for (uint32_t vt : find_vtable(rows[k].rtti))
            for (uint32_t s = drva; s + 8 <= drva + dsize; s += 8)
                if (*(const uint64_t*)(g_image.data() + s) == g_base + vt) {
                    at.emplace(g_base + s, k);
                    if (rows[k].type)
                        add_offset("Variant", (std::string("Type") + rows[k].name).c_str(), s);
                }
    // a variant is {type, manager, storage}
    add_offset("Variant", "Storage", 2 * sizeof(void*));
    if (at.empty())
        return;
    // a live Variant is {TType*, manager table}, the manager that follows each TType most often is the real one
    uint64_t lo = at.begin()->first, hi = at.rbegin()->first;
    std::vector<std::map<uint64_t, int>> votes(n);
    std::vector<uint64_t> buf(0x80000), hits;
    MEMORY_BASIC_INFORMATION mbi{};
    for (uint64_t a = 0x10000; a < 0x00007FFFFFFFFFFF && VirtualQueryEx(g_proc, (LPCVOID)a, &mbi, sizeof(mbi)) == sizeof(mbi); a = (uint64_t)mbi.BaseAddress + mbi.RegionSize) {
        if (mbi.State != MEM_COMMIT || mbi.Type == MEM_IMAGE || (mbi.Protect & (PAGE_GUARD | PAGE_NOACCESS)) || !(mbi.Protect & (PAGE_READWRITE | PAGE_WRITECOPY)))
            continue;
        for (uint64_t o = 0; o < mbi.RegionSize; o += buf.size() * 8) {
            size_t bytes = (size_t)std::min<uint64_t>(buf.size() * 8, mbi.RegionSize - o);
            if (!read_bytes((uint64_t)mbi.BaseAddress + o, buf.data(), bytes))
                continue;
            for (size_t i = 0; i + 1 < bytes / 8; i++) {
                if (buf[i] < lo || buf[i] > hi)
                    continue;
                auto it = at.find(buf[i]);
                uint64_t m = buf[i + 1];
                if (it != at.end() && m >= g_base + drva && m < g_base + drva + dsize) {
                    votes[it->second][m]++;
                    hits.push_back((uint64_t)mbi.BaseAddress + o + i * 8);
                }
            }
        }
    }
    // variants in an argument list sit one after another, their common distance is the size of a variant
    std::sort(hits.begin(), hits.end());
    std::map<uint64_t, int> gaps;
    for (size_t i = 0; i + 1 < hits.size(); i++)
        if (hits[i + 1] - hits[i] >= 0x20 && hits[i + 1] - hits[i] <= 0x100)
            gaps[hits[i + 1] - hits[i]]++;
    // a storage that holds a coordinate frame is the smallest, longer distances come from records that hold a variant
    for (const auto& kv : gaps)
        if (kv.first >= 2 * sizeof(void*) + 0x30 && kv.second >= 8) {
            add_offset("Variant", "Size", kv.first);
            break;
        }
    for (size_t k = 0; k < n; k++) {
        int top = 0;
        uint64_t best = 0;
        for (const auto& kv : votes[k])
            if (kv.second > top) {
                top = kv.second;
                best = kv.first;
            }
        if (best)
            add_offset("Variant", (std::string("Mgr") + rows[k].name).c_str(), best - g_base);
    }
}
