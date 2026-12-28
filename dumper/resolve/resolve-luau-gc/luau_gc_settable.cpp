#include "resolve/resolve-luau-gc/luau_gc_settable.h"
#include "code/scan-calls/scan_calls.h"
#include "code/scan-lea-refs/scan_lea_refs.h"
#include "core/add-offset/add_offset.h"
#include "image/load-image/load_image.h"
#include "resolve/resolve-luau-gc/luau_gc_util.h"
#include <algorithm>
#include <cstring>
#include <map>
#include <utility>
#include <vector>

// Lua error that only luaV_settable raises when table byte +6 (readonly) is set.
static const char kReadonlyError[] = "attempt to modify a readonly table";

// All .rdata/.data RVAs holding the readonly error string.
static std::vector<uint32_t> lgc_readonly_strings() {
    std::vector<uint32_t> out;
    uint32_t rva = 0;
    if (lgc_find_cstr(kReadonlyError, true, rva))
        out.push_back(rva);
    // Raw fallback: the string may sit in a pool where the byte before it is not zero.
    const uint32_t n = (uint32_t)sizeof(kReadonlyError);  // includes the trailing NUL
    const char* sections[] = { ".rdata", ".data" };
    for (const char* sec : sections) {
        uint32_t sr = 0, ss = 0;
        if (!lgc_section(sec, sr, ss) || ss < n)
            continue;
        if ((uint64_t)sr + ss > g_image.size())
            continue;
        for (uint32_t p = sr; p + n <= sr + ss; p++) {
            if (g_image[p] != 'a')
                continue;
            if (memcmp(&g_image[p], kReadonlyError, n) != 0)
                continue;
            if (std::find(out.begin(), out.end(), p) == out.end())
                out.push_back(p);
        }
    }
    return out;
}

// Code RVAs that load a RIP-relative address equal to target.
static std::vector<uint32_t> lgc_lea_sites_to(uint32_t target) {
    std::vector<uint32_t> out;
    auto it = g_lea.find(target);
    if (it != g_lea.end())
        out = it->second;
    if (!out.empty())
        return out;

    uint32_t tr = 0, ts = 0;
    if (!lgc_text(tr, ts) || ts <= 8)
        return out;
    const uint32_t end = tr + ts;
    for (uint32_t p = tr; p + 6 <= end; p++) {
        uint32_t len = 0;
        if ((g_image[p] & 0xF0) == 0x40 && p + 7 <= end && g_image[p + 1] == 0x8D &&
            (g_image[p + 2] & 0xC7) == 0x05) {
            len = 7;  // [REX] 8D modrm disp32
        } else if (g_image[p] == 0x8D && (g_image[p + 1] & 0xC7) == 0x05) {
            if (p > tr && (g_image[p - 1] & 0xF0) == 0x40)
                continue;  // inside a REX-prefixed lea already handled above
            len = 6;  // 8D modrm disp32
        }
        if (!len)
            continue;
        int32_t rel = (int32_t)lgc_u32(p + len - 4);
        uint32_t dst = (uint32_t)((int64_t)p + len + rel);
        if (dst == target && std::find(out.begin(), out.end(), p) == out.end())
            out.push_back(p);
    }
    return out;
}

// Small helpers that take the readonly error path.
static std::vector<uint32_t> lgc_readonly_helpers(const std::vector<uint32_t>& strings) {
    std::vector<uint32_t> out;
    for (uint32_t s : strings) {
        for (uint32_t site : lgc_lea_sites_to(s)) {
            uint32_t fn = lgc_func_start(site);
            if (!fn || !lgc_in_text(fn))
                continue;
            // Reject raw byte matches that are not a real instruction inside the function.
            bool in_stream = false;
            for (const LgcInsn& in : lgc_disasm(fn)) {
                if (in.rva == site) {
                    in_stream = true;
                    break;
                }
            }
            if (!in_stream)
                continue;
            if (std::find(out.begin(), out.end(), fn) == out.end())
                out.push_back(fn);
        }
    }
    std::sort(out.begin(), out.end());
    return out;
}

static std::vector<uint32_t> lgc_function_callers(uint32_t fn) {
    return lgc_callers(fn);
}

struct LgcSettableCandidate {
    uint32_t fn = 0;
    uint32_t size = 0;
    std::vector<std::pair<uint32_t, int>> vm_callers;  // (caller fn, call count)
};

// Large callers (VM interpreter bodies) and how many times each calls fn.
static void lgc_large_callers(uint32_t fn, std::vector<std::pair<uint32_t, int>>& out) {
    auto it = g_calls.find(fn);
    if (it == g_calls.end())
        return;
    std::map<uint32_t, int> counts;
    for (uint32_t site : it->second) {
        uint32_t c = lgc_func_start(site);
        if (!c || c == fn)
            continue;
        counts[c]++;
    }
    for (const auto& kv : counts) {
        if (lgc_func_size(kv.first) > 0x8000)
            out.push_back({ kv.first, kv.second });
    }
    std::sort(out.begin(), out.end(), [](const std::pair<uint32_t, int>& a, const std::pair<uint32_t, int>& b) {
        if (a.second != b.second)
            return a.second > b.second;
        return a.first < b.first;
    });
}

void resolve_luau_gc_settable() {
    std::vector<uint32_t> strings = lgc_readonly_strings();
    if (strings.empty())
        return;
    std::vector<uint32_t> helpers = lgc_readonly_helpers(strings);
    if (helpers.empty())
        return;

    std::vector<LgcSettableCandidate> candidates;
    for (uint32_t helper : helpers) {
        for (uint32_t fn : lgc_function_callers(helper)) {
            uint32_t size = lgc_func_size(fn);
            if (size < 0x400 || size > 0x4000)
                continue;
            bool seen = false;
            for (const LgcSettableCandidate& c : candidates)
                if (c.fn == fn)
                    seen = true;
            if (seen)
                continue;
            // Confirm the call site is a real direct CALL inside the function body.
            std::vector<uint32_t> callees = lgc_callees(fn);
            if (std::find(callees.begin(), callees.end(), helper) == callees.end())
                continue;
            LgcSettableCandidate cand;
            cand.fn = fn;
            cand.size = size;
            lgc_large_callers(fn, cand.vm_callers);
            // The table setter is called from at least the two VM interpreter bodies.
            if (cand.vm_callers.size() >= 2)
                candidates.push_back(cand);
        }
    }
    if (candidates.empty())
        return;
    std::sort(candidates.begin(), candidates.end(), [](const LgcSettableCandidate& a, const LgcSettableCandidate& b) {
        if (a.vm_callers.size() != b.vm_callers.size())
            return a.vm_callers.size() > b.vm_callers.size();
        if (a.size != b.size)
            return a.size > b.size;
        return a.fn < b.fn;
    });
    add_offset("Luau", "luaV_settable", candidates[0].fn);
}
