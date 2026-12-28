#include "resolve/resolve-luau-gc/luau_gc_util.h"
#include "code/scan-calls/scan_calls.h"
#include "data/find-cstring/find_cstring.h"
#include "image/find-section/find_section.h"
#include "image/load-image/load_image.h"
#include "process/attach/attach.h"
#include <algorithm>
#include <cstring>

bool lgc_section(const char* name, uint32_t& rva, uint32_t& size) {
    return find_section(name, rva, size);
}

bool lgc_text(uint32_t& rva, uint32_t& size) {
    return find_section(".text", rva, size);
}

bool lgc_in_text(uint32_t rva) {
    uint32_t tr = 0, ts = 0;
    return lgc_text(tr, ts) && rva >= tr && rva < tr + ts;
}

uint8_t lgc_u8(uint32_t rva) {
    if ((size_t)rva + 1 > g_image.size())
        return 0;
    return g_image[rva];
}

uint32_t lgc_u32(uint32_t rva) {
    if ((size_t)rva + 4 > g_image.size())
        return 0;
    uint32_t v = 0;
    memcpy(&v, &g_image[rva], 4);
    return v;
}

uint64_t lgc_u64(uint32_t rva) {
    if ((size_t)rva + 8 > g_image.size())
        return 0;
    uint64_t v = 0;
    memcpy(&v, &g_image[rva], 8);
    return v;
}

bool lgc_zero(uint32_t rva, uint32_t n) {
    if ((uint64_t)rva + n > g_image.size())
        return false;
    for (uint32_t i = 0; i < n; i++)
        if (g_image[rva + i])
            return false;
    return true;
}

bool lgc_find_cstr(const char* s, bool exact, uint32_t& out) {
    out = find_cstring(s, exact);
    return out != 0;
}

// ---- function bounds (.pdata is the same source IDA uses for function_of) ----
struct LgcPdataEntry {
    uint32_t begin;
    uint32_t end;
    uint32_t unwind;
};

static std::vector<LgcPdataEntry> g_lgc_pdata;
static bool g_lgc_pdata_loaded = false;

static void lgc_load_pdata() {
    if (g_lgc_pdata_loaded)
        return;
    g_lgc_pdata_loaded = true;
    uint32_t rva = 0, size = 0;
    if (!find_section(".pdata", rva, size))
        return;
    for (uint32_t p = rva; p + 12 <= rva + size; p += 12) {
        uint32_t b = lgc_u32(p), e = lgc_u32(p + 4), u = lgc_u32(p + 8);
        if (!lgc_in_text(b) || e <= b || !lgc_in_text(e - 1))
            continue;
        g_lgc_pdata.push_back({ b, e, u });
    }
    std::sort(g_lgc_pdata.begin(), g_lgc_pdata.end(), [](const LgcPdataEntry& a, const LgcPdataEntry& b) {
        return a.begin < b.begin || (a.begin == b.begin && a.end < b.end);
    });
    // A function can have several contiguous RUNTIME_FUNCTION entries (split
    // chunks). Chained entries carry UNW_FLAG_CHAININFO (bit 2 of the flags in
    // the first UNWIND_INFO byte, byte bit 0x20) and IDA's function_of returns
    // them as one function. Adjacent separate functions do not have that flag.
    std::vector<LgcPdataEntry> merged;
    merged.reserve(g_lgc_pdata.size());
    for (const LgcPdataEntry& e : g_lgc_pdata) {
        bool chained = e.unwind != 0 && (uint64_t)e.unwind + 4 <= g_image.size() && (lgc_u8(e.unwind) & 0x20) != 0;
        if (chained && !merged.empty() && e.begin == merged.back().end) {
            merged.back().end = e.end;
            continue;
        }
        merged.push_back(e);
    }
    g_lgc_pdata.swap(merged);
}

static bool lgc_pdata_lookup(uint32_t rva, LgcFunc& out) {
    lgc_load_pdata();
    if (g_lgc_pdata.empty())
        return false;
    auto it = std::upper_bound(g_lgc_pdata.begin(), g_lgc_pdata.end(), rva, [](uint32_t v, const LgcPdataEntry& e) {
        return v < e.begin;
    });
    while (it != g_lgc_pdata.begin()) {
        --it;
        if (rva >= it->begin && rva < it->end) {
            out.begin = it->begin;
            out.end = it->end;
            return true;
        }
        if (it->begin + 0x10000u < rva)
            break;
    }
    return false;
}

// Padding based fallback for images without a usable .pdata table.
static bool lgc_pad_lookup(uint32_t rva, LgcFunc& out) {
    uint32_t tr = 0, ts = 0;
    if (!lgc_text(tr, ts) || rva < tr || rva >= tr + ts)
        return false;
    uint32_t start = 0;
    for (uint32_t b = rva & ~0xFu; b >= tr + 0x10u; b -= 0x10u) {
        if (g_image[b - 1] == 0xCC && g_image[b] != 0xCC) {
            start = b;
            break;
        }
    }
    if (!start)
        return false;
    uint32_t end = tr + ts;
    for (uint32_t e = (start + 0x10u) & ~0xFu; e + 1 <= tr + ts; e += 0x10u) {
        if (g_image[e - 1] == 0xCC && g_image[e] != 0xCC) {
            end = e;
            break;
        }
    }
    if (end <= start)
        return false;
    out.begin = start;
    out.end = end;
    return true;
}

bool lgc_func_bounds(uint32_t rva, LgcFunc& out) {
    if (lgc_pdata_lookup(rva, out))
        return true;
    return lgc_pad_lookup(rva, out);
}

uint32_t lgc_func_start(uint32_t rva) {
    LgcFunc f;
    return lgc_func_bounds(rva, f) ? f.begin : 0;
}

uint32_t lgc_func_end(uint32_t fn) {
    LgcFunc f;
    return lgc_func_bounds(fn, f) ? f.end : 0;
}

uint32_t lgc_func_size(uint32_t fn) {
    LgcFunc f;
    if (!lgc_func_bounds(fn, f) || f.begin != fn)
        return 0;
    return f.end - f.begin;
}

// Decode straight from the cached image. decode_insn() caps the buffer at the
// next 4 KB page boundary, so a large function whose instruction crosses a
// page would be cut off there; the finder needs the whole function.
bool lgc_decode(uint32_t rva, LgcInsn& out) {
    if ((uint64_t)rva >= g_image.size())
        return false;
    static ZydisDecoder dec;
    static bool ready = false;
    if (!ready) {
        ZydisDecoderInit(&dec, ZYDIS_MACHINE_MODE_LONG_64, ZYDIS_STACK_WIDTH_64);
        ready = true;
    }
    size_t avail = std::min<size_t>(16, g_image.size() - rva);
    const uint8_t* p = g_image.data() + rva;
    // A page that load_image() never captured is all zeros; do not decode it.
    bool any = false;
    for (size_t i = 0; i < avail; i++) {
        if (p[i]) {
            any = true;
            break;
        }
    }
    if (!any)
        return false;
    out.insn = {};
    for (auto& op : out.ops)
        op = {};
    if (!ZYAN_SUCCESS(ZydisDecoderDecodeFull(&dec, p, avail, &out.insn, out.ops)))
        return false;
    return out.insn.length != 0;
}

std::vector<LgcInsn> lgc_disasm(uint32_t fn) {
    std::vector<LgcInsn> out;
    if (!lgc_in_text(fn))
        return out;
    LgcFunc f;
    if (!lgc_func_bounds(fn, f) || f.end <= fn)
        return out;
    uint32_t limit = std::min<uint32_t>(f.end, fn + 0x30000u);
    uint32_t rva = fn;
    while (rva < limit && out.size() < 60000) {
        LgcInsn in{};
        in.rva = rva;
        if (!lgc_decode(rva, in))
            break;
        out.push_back(in);
        rva += in.insn.length;
    }
    return out;
}

std::vector<uint32_t> lgc_callees(uint32_t fn) {
    std::vector<uint32_t> out;
    for (const LgcInsn& in : lgc_disasm(fn)) {
        if (in.insn.mnemonic != ZYDIS_MNEMONIC_CALL || in.insn.length != 5 || lgc_u8(in.rva) != 0xE8)
            continue;
        int32_t rel = (int32_t)lgc_u32(in.rva + 1);
        uint32_t t = (uint32_t)((int64_t)in.rva + 5 + rel);
        if (!lgc_in_text(t) || t == fn)
            continue;
        if (std::find(out.begin(), out.end(), t) == out.end())
            out.push_back(t);
    }
    return out;
}

std::vector<uint32_t> lgc_callers(uint32_t fn) {
    std::vector<uint32_t> out;
    auto it = g_calls.find(fn);
    if (it == g_calls.end())
        return out;
    for (uint32_t site : it->second) {
        uint32_t c = lgc_func_start(site);
        if (!c || c == fn)
            continue;
        if (std::find(out.begin(), out.end(), c) == out.end())
            out.push_back(c);
    }
    return out;
}

// ---- Zydis operand helpers ----
ZydisRegister lgc_reg_root(ZydisRegister r) {
    if (r == ZYDIS_REGISTER_NONE)
        return r;
    ZydisRegister big = ZydisRegisterGetLargestEnclosing(ZYDIS_MACHINE_MODE_LONG_64, r);
    return big == ZYDIS_REGISTER_NONE ? r : big;
}

bool lgc_same_reg(ZydisRegister a, ZydisRegister b) {
    if (a == ZYDIS_REGISTER_NONE || b == ZYDIS_REGISTER_NONE)
        return false;
    return lgc_reg_root(a) == lgc_reg_root(b);
}

bool lgc_op_reg(const ZydisDecodedOperand& op, ZydisRegister r) {
    return op.type == ZYDIS_OPERAND_TYPE_REGISTER && lgc_same_reg(op.reg.value, r);
}

bool lgc_op_imm(const ZydisDecodedOperand& op, int64_t& val) {
    if (op.type != ZYDIS_OPERAND_TYPE_IMMEDIATE)
        return false;
    val = op.imm.is_signed ? op.imm.value.s : (int64_t)op.imm.value.u;
    return true;
}

// ---- anchors ----
uint32_t lgc_find_lua_b() {
    uint32_t str = 0;
    if (!lgc_find_cstr("collectgarbage", true, str))
        return 0;
    uint64_t want = g_base + str;
    const char* sections[] = { ".rdata", ".data" };
    for (const char* sec : sections) {
        uint32_t rva = 0, size = 0;
        if (!find_section(sec, rva, size))
            continue;
        for (uint32_t p = rva; p + 16 <= rva + size; p += 8) {
            if (lgc_u64(p) != want)
                continue;
            for (int d : { 0, -8, 8 }) {
                int64_t base = (int64_t)p + d;
                if (base < (int64_t)rva || base + 16 > (int64_t)rva + size)
                    continue;
                if (lgc_u64((uint32_t)base) != want)
                    continue;
                uint64_t fnv = lgc_u64((uint32_t)base + 8);
                if (fnv < g_base || fnv - g_base >= g_size)
                    continue;
                uint32_t fr = (uint32_t)(fnv - g_base);
                if (lgc_in_text(fr))
                    return fr;
            }
        }
    }
    return 0;
}

struct LgcGcScore {
    int score = 0;
    int evidence = 0;
    bool lists = false;
};

// Heuristic used only to rank the direct callees of luaB_collectgarbage.
// The strongest signal is the full GC shape: three qword list heads cleared
// right before a byte field is set to 4. No field offset is hard-coded.
static LgcGcScore lgc_score_gc_fn(const std::vector<LgcInsn>& ins) {
    LgcGcScore r;
    if (ins.empty())
        return r;
    std::vector<int64_t> state_disps;
    std::vector<size_t> state_idx;
    std::vector<ZydisRegister> state_base;
    for (size_t i = 0; i < ins.size(); i++) {
        const LgcInsn& in = ins[i];
        if (in.insn.mnemonic != ZYDIS_MNEMONIC_MOV || in.insn.operand_count_visible < 2)
            continue;
        const ZydisDecodedOperand& dst = in.ops[0];
        const ZydisDecodedOperand& src = in.ops[1];
        if (dst.type != ZYDIS_OPERAND_TYPE_MEMORY || dst.size != 8 || src.type != ZYDIS_OPERAND_TYPE_IMMEDIATE)
            continue;
        if (!dst.mem.disp.has_displacement || dst.mem.index != ZYDIS_REGISTER_NONE)
            continue;
        ZydisRegister base = lgc_reg_root(dst.mem.base);
        if (base == ZYDIS_REGISTER_NONE || base == ZYDIS_REGISTER_RSP)
            continue;
        int64_t d = dst.mem.disp.value;
        int64_t v = src.imm.is_signed ? src.imm.value.s : (int64_t)src.imm.value.u;
        if (d <= 0 || d >= 0x400 || v != 4)
            continue;
        state_disps.push_back(d);
        state_idx.push_back(i);
        state_base.push_back(base);
    }
    for (size_t k = 0; k < state_idx.size(); k++)
        r.score += 5;
    if (!state_disps.empty()) {
        for (size_t i = 0; i < ins.size(); i++) {
            const LgcInsn& in = ins[i];
            for (uint8_t o = 0; o < in.insn.operand_count_visible && o < ZYDIS_MAX_OPERAND_COUNT; o++) {
                const ZydisDecodedOperand& op = in.ops[o];
                if (op.type != ZYDIS_OPERAND_TYPE_MEMORY || op.size != 8)
                    continue;
                ZydisRegister base = lgc_reg_root(op.mem.base);
                if (base == ZYDIS_REGISTER_NONE || base == ZYDIS_REGISTER_RSP)
                    continue;
                int64_t d = op.mem.disp.has_displacement ? op.mem.disp.value : 0;
                bool is_state = false;
                for (int64_t sd : state_disps)
                    if (d == sd)
                        is_state = true;
                bool is_store = false;
                for (size_t j = 0; j < state_idx.size(); j++)
                    if (state_idx[j] == i && lgc_same_reg(state_base[j], base))
                        is_store = true;
                if (is_state && !is_store) {
                    r.score += 3;
                    r.evidence++;
                }
            }
        }
    }
    // Full GC clears three qword list heads right before gcstate = 4.
    for (size_t k = 0; k < state_idx.size(); k++) {
        size_t i = state_idx[k];
        ZydisRegister base = state_base[k];
        int64_t state_disp = state_disps[k];
        std::vector<int64_t> cleared;
        size_t lo = i > 12 ? i - 12 : 0;
        for (size_t j = lo; j < i; j++) {
            const LgcInsn& p = ins[j];
            if (p.insn.mnemonic != ZYDIS_MNEMONIC_MOV || p.insn.operand_count_visible < 2)
                continue;
            const ZydisDecodedOperand& dst = p.ops[0];
            const ZydisDecodedOperand& src = p.ops[1];
            if (dst.type != ZYDIS_OPERAND_TYPE_MEMORY || dst.size != 64)
                continue;
            if (!lgc_same_reg(dst.mem.base, base) || dst.mem.index != ZYDIS_REGISTER_NONE)
                continue;
            if (src.type != ZYDIS_OPERAND_TYPE_REGISTER && src.type != ZYDIS_OPERAND_TYPE_IMMEDIATE)
                continue;
            int64_t d2 = dst.mem.disp.has_displacement ? p.ops[0].mem.disp.value : 0;
            if (d2 == state_disp || d2 < 0 || d2 >= 0x400)
                continue;
            if (std::find(cleared.begin(), cleared.end(), d2) == cleared.end())
                cleared.push_back(d2);
        }
        if (cleared.size() >= 3) {
            r.lists = true;
            r.score += 100;
            r.evidence += (int)cleared.size();
        }
    }
    return r;
}

uint32_t lgc_find_fullgc(uint32_t lua_b) {
    if (!lua_b)
        lua_b = lgc_find_lua_b();
    if (!lua_b)
        return 0;
    uint32_t best_fn = 0;
    LgcGcScore best;
    for (uint32_t fn : lgc_callees(lua_b)) {
        std::vector<LgcInsn> ins = lgc_disasm(fn);
        LgcGcScore s = lgc_score_gc_fn(ins);
        if (s.score <= 0)
            continue;
        if (!best_fn || s.score > best.score || (s.score == best.score && s.evidence > best.evidence) ||
            (s.score == best.score && s.evidence == best.evidence && fn < best_fn)) {
            best_fn = fn;
            best = s;
        }
    }
    return best_fn;
}

LgcNewstate lgc_find_newstate() {
    LgcNewstate best;
    uint32_t tr = 0, ts = 0;
    if (!lgc_text(tr, ts))
        return best;
    std::vector<uint32_t> funcs;
    uint32_t tend = tr + ts;
    for (uint32_t i = tr; i + 4 <= tend; i++) {
        if (lgc_u32(i) != 0xC8)
            continue;
        uint32_t jmax = std::min<uint32_t>(i + 4 + 24, tend - 4);
        for (uint32_t j = i + 7; j <= jmax; j++) {
            if (lgc_u32(j) != 0xC8)
                continue;
            uint32_t kmax = std::min<uint32_t>(j + 4 + 35, tend - 4);
            for (uint32_t k = j + 5; k <= kmax; k++) {
                if (lgc_u32(k) != 0x0400)
                    continue;
                uint32_t fn = lgc_func_start(i);
                if (fn && std::find(funcs.begin(), funcs.end(), fn) == funcs.end())
                    funcs.push_back(fn);
                i = k;  // skip this match
                break;
            }
        }
    }
    for (uint32_t fn : funcs) {
        std::vector<LgcInsn> ins = lgc_disasm(fn);
        ZydisRegister g_reg = ZYDIS_REGISTER_NONE;
        int pause_count = 0;
        int64_t pause_disp[2] = { 0, 0 };
        int64_t step_disp = -1;
        for (const LgcInsn& in : ins) {
            if (in.insn.mnemonic != ZYDIS_MNEMONIC_MOV || in.insn.operand_count_visible < 2)
                continue;
            const ZydisDecodedOperand& dst = in.ops[0];
            const ZydisDecodedOperand& src = in.ops[1];
            if (dst.type != ZYDIS_OPERAND_TYPE_MEMORY || dst.size != 32 || src.type != ZYDIS_OPERAND_TYPE_IMMEDIATE)
                continue;
            if (!dst.mem.disp.has_displacement || dst.mem.index != ZYDIS_REGISTER_NONE)
                continue;
            int64_t v = src.imm.is_signed ? src.imm.value.s : (int64_t)src.imm.value.u;
            int64_t d = dst.mem.disp.value;
            if (v == 0xC8 && pause_count < 2) {
                if (g_reg == ZYDIS_REGISTER_NONE)
                    g_reg = lgc_reg_root(dst.mem.base);
                else if (!lgc_same_reg(g_reg, dst.mem.base))
                    continue;
                pause_disp[pause_count++] = d;
            } else if (v == 0x400) {
                step_disp = d;
            }
        }
        if (g_reg == ZYDIS_REGISTER_NONE || pause_count < 2 || step_disp < 0)
            continue;
        uint32_t g_off = 0, l_global = 0, mainthread = 0;
        ZydisRegister l_reg = ZYDIS_REGISTER_NONE;
        for (size_t i = 0; i < ins.size() && !g_off; i++) {
            const LgcInsn& in = ins[i];
            if (in.insn.mnemonic != ZYDIS_MNEMONIC_LEA || in.insn.operand_count_visible < 2)
                continue;
            if (!lgc_op_reg(in.ops[0], g_reg) || in.ops[1].type != ZYDIS_OPERAND_TYPE_MEMORY)
                continue;
            const ZydisDecodedOperand& mem = in.ops[1];
            ZydisRegister base = mem.mem.base;
            if (base == ZYDIS_REGISTER_NONE || lgc_same_reg(base, g_reg) || mem.mem.index != ZYDIS_REGISTER_NONE)
                continue;
            if (!mem.mem.disp.has_displacement)
                continue;
            int64_t off = mem.mem.disp.value;
            if (off <= 0 || off >= 0x10000)
                continue;
            for (size_t j = i + 1; j < ins.size() && j <= i + 12; j++) {
                const LgcInsn& m = ins[j];
                if (m.insn.mnemonic != ZYDIS_MNEMONIC_MOV || m.insn.operand_count_visible < 2)
                    continue;
                if (m.ops[0].type != ZYDIS_OPERAND_TYPE_MEMORY || m.ops[0].size != 64)
                    continue;
                if (!lgc_same_reg(m.ops[0].mem.base, base) || !lgc_op_reg(m.ops[1], g_reg))
                    continue;
                int64_t d2 = m.ops[0].mem.disp.has_displacement ? m.ops[0].mem.disp.value : 0;
                if (d2 <= 0 || d2 >= 0x10000)
                    continue;
                g_off = (uint32_t)off;
                l_global = (uint32_t)d2;
                l_reg = base;
                break;
            }
        }
        if (!g_off || !l_global || l_reg == ZYDIS_REGISTER_NONE)
            continue;
        for (const LgcInsn& in : ins) {
            if (in.insn.mnemonic != ZYDIS_MNEMONIC_MOV || in.insn.operand_count_visible < 2)
                continue;
            if (in.ops[0].type != ZYDIS_OPERAND_TYPE_MEMORY || in.ops[0].size != 64)
                continue;
            if (!lgc_same_reg(in.ops[0].mem.base, g_reg) || !lgc_op_reg(in.ops[1], l_reg))
                continue;
            int64_t d = in.ops[0].mem.disp.has_displacement ? in.ops[0].mem.disp.value : 0;
            if (d > 0 && d < 0x10000) {
                mainthread = (uint32_t)d;
                break;
            }
        }
        if (!mainthread)
            continue;
        LgcNewstate cand;
        cand.fn = fn;
        cand.g_off = g_off;
        cand.l_global = l_global;
        cand.gcpause = (uint32_t)pause_disp[0];
        cand.gcstepmul = (uint32_t)pause_disp[1];
        cand.gcstepsize = (uint32_t)step_disp;
        cand.mainthread = mainthread;
        // Prefer the most complete candidate, then the smallest field layout.
        bool better = !best.fn ||
            (cand.g_off + cand.l_global + cand.gcpause < best.g_off + best.l_global + best.gcpause);
        if (better)
            best = cand;
    }
    return best;
}
