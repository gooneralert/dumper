#include "resolve/resolve-luau-gc/luau_gc_globals.h"
#include "resolve/resolve-luau-gc/luau_gc_util.h"
#include "core/add-offset/add_offset.h"
#include <algorithm>
#include <cstdint>
#include <vector>

// Port of find_newstate / find_step_fields / find_gc_byte_fields /
// find_cleared_lists / find_string_table_fields from
// docs/find_luau_gc_offsets.py. Every offset comes from a code shape in the
// cached image, never from an address or field offset baked into this file.

// Simple [base + disp] memory operand with no index register.
static bool lgc_simple_mem(const ZydisDecodedOperand& op, ZydisRegister& base, int64_t& disp, bool require_disp) {
    if (op.type != ZYDIS_OPERAND_TYPE_MEMORY)
        return false;
    if (op.mem.index != ZYDIS_REGISTER_NONE)
        return false;
    if (require_disp && !op.mem.disp.has_displacement)
        return false;
    ZydisRegister b = lgc_reg_root(op.mem.base);
    if (b == ZYDIS_REGISTER_NONE || b == ZYDIS_REGISTER_RSP || b == ZYDIS_REGISTER_RIP)
        return false;
    base = b;
    disp = op.mem.disp.has_displacement ? op.mem.disp.value : 0;
    return true;
}

static int64_t lgc_imm_val(const ZydisDecodedOperand& op) {
    int64_t v = 0;
    if (!lgc_op_imm(op, v))
        return 0;
    return v;
}

// ---- luaC_step: debt = totalbytes - GCthreshold ----
struct LgcStepCandidate {
    bool found = false;
    uint32_t fn = 0;
    uint32_t threshold = 0;
    uint32_t totalbytes = 0;
    int score = 0;
};

static LgcStepCandidate lgc_find_step(uint32_t lua_b, uint32_t l_global, uint32_t gcstate) {
    LgcStepCandidate best;
    std::vector<uint32_t> seen;
    for (uint32_t fn : lgc_callees(lua_b)) {
        if (std::find(seen.begin(), seen.end(), fn) != seen.end())
            continue;
        seen.push_back(fn);
        uint32_t size = lgc_func_size(fn);
        if (size < 0x80 || size > 0x1000)
            continue;
        std::vector<LgcInsn> ins = lgc_disasm(fn);
        if (ins.empty())
            continue;

        // G is loaded from L + LuaState::Global near the function entry.
        ZydisRegister g_reg = ZYDIS_REGISTER_NONE;
        if (l_global) {
            size_t lim = std::min<size_t>(ins.size(), 24);
            for (size_t i = 0; i < lim; i++) {
                const LgcInsn& in = ins[i];
                if (in.insn.mnemonic != ZYDIS_MNEMONIC_MOV || in.insn.operand_count_visible < 2)
                    continue;
                if (in.ops[0].type != ZYDIS_OPERAND_TYPE_REGISTER)
                    continue;
                ZydisRegister base = ZYDIS_REGISTER_NONE;
                int64_t disp = 0;
                if (!lgc_simple_mem(in.ops[1], base, disp, true))
                    continue;
                if (disp == (int64_t)l_global) {
                    g_reg = in.ops[0].reg.value;
                    break;
                }
            }
            if (g_reg == ZYDIS_REGISTER_NONE)
                continue;
        }

        int score_base = 0;
        if (gcstate) {
            for (const LgcInsn& in : ins) {
                bool hit = false;
                for (uint8_t o = 0; o < in.insn.operand_count_visible && o < ZYDIS_MAX_OPERAND_COUNT; o++) {
                    const ZydisDecodedOperand& op = in.ops[o];
                    if (op.type == ZYDIS_OPERAND_TYPE_MEMORY && op.size == 8 && op.mem.disp.has_displacement &&
                        op.mem.disp.value == (int64_t)gcstate) {
                        hit = true;
                        break;
                    }
                }
                if (hit) {
                    score_base = 10;
                    break;
                }
            }
        }

        for (size_t i = 0; i < ins.size(); i++) {
            const LgcInsn& in = ins[i];
            if (in.insn.mnemonic != ZYDIS_MNEMONIC_MOV || in.insn.operand_count_visible < 2)
                continue;
            if (in.ops[0].type != ZYDIS_OPERAND_TYPE_REGISTER)
                continue;
            if (in.ops[1].type != ZYDIS_OPERAND_TYPE_MEMORY || in.ops[1].size != 64)
                continue;
            ZydisRegister base = ZYDIS_REGISTER_NONE;
            int64_t disp = 0;
            if (!lgc_simple_mem(in.ops[1], base, disp, true))
                continue;
            if (g_reg != ZYDIS_REGISTER_NONE && !lgc_same_reg(base, g_reg))
                continue;
            if (disp <= 0 || disp > 0x100)
                continue;
            ZydisRegister reg = in.ops[0].reg.value;
            size_t hi = std::min<size_t>(ins.size(), i + 6);
            for (size_t j = i + 1; j < hi; j++) {
                const LgcInsn& s = ins[j];
                if (s.insn.mnemonic != ZYDIS_MNEMONIC_SUB || s.insn.operand_count_visible < 2)
                    continue;
                if (!lgc_op_reg(s.ops[0], reg))
                    continue;
                if (s.ops[1].type != ZYDIS_OPERAND_TYPE_MEMORY || s.ops[1].size != 64)
                    continue;
                ZydisRegister sbase = ZYDIS_REGISTER_NONE;
                int64_t sdisp = 0;
                if (!lgc_simple_mem(s.ops[1], sbase, sdisp, false))
                    continue;
                if (!lgc_same_reg(sbase, base))
                    continue;
                if (sdisp < 0 || sdisp == disp)
                    continue;
                LgcStepCandidate c;
                c.found = true;
                c.fn = fn;
                c.threshold = (uint32_t)sdisp;
                c.totalbytes = (uint32_t)disp;
                c.score = score_base;
                if (!best.found || c.score > best.score || (c.score == best.score && c.fn < best.fn))
                    best = c;
                break;
            }
        }
    }
    return best;
}

// ---- GC byte fields and roots ----
struct LgcByteFields {
    bool has_state = false;
    bool has_white = false;
    uint32_t gcstate = 0;
    uint32_t currentwhite = 0;
};

static void lgc_walk_tree(uint32_t fn, int depth, std::vector<uint32_t>& roots, std::vector<uint32_t>& seen) {
    if (!fn || !lgc_in_text(fn) || depth < 0)
        return;
    if (std::find(seen.begin(), seen.end(), fn) != seen.end())
        return;
    seen.push_back(fn);
    uint32_t size = lgc_func_size(fn);
    if (size == 0 || size > 0x3000)
        return;
    if (std::find(roots.begin(), roots.end(), fn) == roots.end())
        roots.push_back(fn);
    if (depth == 0)
        return;
    for (uint32_t callee : lgc_callees(fn))
        lgc_walk_tree(callee, depth - 1, roots, seen);
}

static void lgc_build_roots(uint32_t lua_b, uint32_t fullgc, uint32_t step, std::vector<uint32_t>& roots) {
    std::vector<uint32_t> seen;
    auto add = [&](uint32_t fn) {
        if (fn && lgc_in_text(fn) && std::find(roots.begin(), roots.end(), fn) == roots.end())
            roots.push_back(fn);
    };
    for (uint32_t callee : lgc_callees(lua_b))
        add(callee);
    lgc_walk_tree(fullgc, 2, roots, seen);
    lgc_walk_tree(step, 2, roots, seen);
    add(lua_b);
}

static uint32_t lgc_pick_most_common(const std::vector<uint32_t>& values, bool& found) {
    std::vector<uint32_t> uniq;
    std::vector<int> counts;
    for (uint32_t v : values) {
        bool hit = false;
        for (size_t i = 0; i < uniq.size(); i++) {
            if (uniq[i] == v) {
                counts[i]++;
                hit = true;
                break;
            }
        }
        if (!hit) {
            uniq.push_back(v);
            counts.push_back(1);
        }
    }
    found = !uniq.empty();
    if (!found)
        return 0;
    size_t best = 0;
    for (size_t i = 1; i < uniq.size(); i++)
        if (counts[i] > counts[best])
            best = i;
    return uniq[best];
}

static LgcByteFields lgc_find_gc_bytes(uint32_t lua_b, uint32_t fullgc, uint32_t step) {
    LgcByteFields out;
    if (!lua_b)
        return out;
    std::vector<uint32_t> roots;
    lgc_build_roots(lua_b, fullgc, step, roots);
    std::vector<uint32_t> states;
    std::vector<uint32_t> whites;

    for (uint32_t fn : roots) {
        for (const LgcInsn& in : lgc_disasm(fn)) {
            if (in.insn.operand_count_visible < 2)
                continue;
            const ZydisDecodedOperand& dst = in.ops[0];
            const ZydisDecodedOperand& src = in.ops[1];
            if (dst.type != ZYDIS_OPERAND_TYPE_MEMORY || dst.size != 8 || src.type != ZYDIS_OPERAND_TYPE_IMMEDIATE)
                continue;
            ZydisRegister base = ZYDIS_REGISTER_NONE;
            int64_t disp = 0;
            if (!lgc_simple_mem(dst, base, disp, true))
                continue;
            if (disp <= 0 || disp > 0x200)
                continue;
            int64_t imm = lgc_imm_val(src);
            if (in.insn.mnemonic == ZYDIS_MNEMONIC_MOV && imm == 4)
                states.push_back((uint32_t)disp);
            else if (in.insn.mnemonic == ZYDIS_MNEMONIC_XOR && imm == 3)
                whites.push_back((uint32_t)disp);
        }
    }

    out.gcstate = lgc_pick_most_common(states, out.has_state);
    out.currentwhite = lgc_pick_most_common(whites, out.has_white);
    return out;
}

// ---- full GC cleared list heads ----
struct LgcLists {
    bool found = false;
    uint32_t gray = 0;
    uint32_t weak = 0;
    uint32_t grayagain = 0;
};

static LgcLists lgc_find_lists(uint32_t fullgc, uint32_t gcstate_hint) {
    LgcLists fallback;
    if (!fullgc)
        return fallback;
    std::vector<LgcInsn> ins = lgc_disasm(fullgc);
    for (size_t i = 0; i < ins.size(); i++) {
        const LgcInsn& in = ins[i];
        if (in.insn.mnemonic != ZYDIS_MNEMONIC_MOV || in.insn.operand_count_visible < 2)
            continue;
        const ZydisDecodedOperand& dst = in.ops[0];
        const ZydisDecodedOperand& src = in.ops[1];
        if (dst.type != ZYDIS_OPERAND_TYPE_MEMORY || dst.size != 8 || src.type != ZYDIS_OPERAND_TYPE_IMMEDIATE)
            continue;
        if (lgc_imm_val(src) != 4)
            continue;
        ZydisRegister base = ZYDIS_REGISTER_NONE;
        int64_t state_disp = 0;
        if (!lgc_simple_mem(dst, base, state_disp, true))
            continue;
        if (state_disp <= 0 || state_disp > 0x400)
            continue;

        std::vector<int64_t> offs;
        size_t lo = i > 12 ? i - 12 : 0;
        for (size_t j = lo; j < i; j++) {
            const LgcInsn& p = ins[j];
            if (p.insn.mnemonic != ZYDIS_MNEMONIC_MOV || p.insn.operand_count_visible < 2)
                continue;
            const ZydisDecodedOperand& p_dst = p.ops[0];
            const ZydisDecodedOperand& p_src = p.ops[1];
            if (p_dst.type != ZYDIS_OPERAND_TYPE_MEMORY || p_dst.size != 64)
                continue;
            if (p_dst.mem.index != ZYDIS_REGISTER_NONE || !p_dst.mem.disp.has_displacement)
                continue;
            if (!lgc_same_reg(p_dst.mem.base, base))
                continue;
            if (p_src.type != ZYDIS_OPERAND_TYPE_REGISTER && p_src.type != ZYDIS_OPERAND_TYPE_IMMEDIATE)
                continue;
            int64_t d2 = p_dst.mem.disp.value;
            if (d2 <= 0 || d2 >= 0x400 || d2 == state_disp)
                continue;
            if (std::find(offs.begin(), offs.end(), d2) == offs.end())
                offs.push_back(d2);
        }
        if (offs.size() < 3)
            continue;
        int64_t picked[3] = { offs[offs.size() - 3], offs[offs.size() - 2], offs[offs.size() - 1] };
        std::sort(picked, picked + 3);
        LgcLists cand;
        cand.found = true;
        cand.gray = (uint32_t)picked[0];
        cand.weak = (uint32_t)picked[1];
        cand.grayagain = (uint32_t)picked[2];
        if (gcstate_hint && (uint32_t)state_disp == gcstate_hint)
            return cand;
        if (!fallback.found)
            fallback = cand;
    }
    return fallback;
}

// ---- string hash table fields (strt_size / strt_hash) ----
struct LgcStrt {
    bool found = false;
    uint32_t size_off = 0;
    uint32_t hash_off = 0;
    int score = -1;
};

struct LgcReadCount {
    ZydisRegister base;
    int64_t disp;
    int count;
};

static LgcStrt lgc_find_strt(uint32_t lua_b) {
    LgcStrt best;
    if (!lua_b)
        return best;
    std::vector<uint32_t> funcs;
    auto add_func = [&](uint32_t fn) {
        if (!fn || !lgc_in_text(fn))
            return;
        if (std::find(funcs.begin(), funcs.end(), fn) != funcs.end())
            return;
        uint32_t size = lgc_func_size(fn);
        if (size < 0x80 || size > 0x5000)
            return;
        funcs.push_back(fn);
    };
    std::vector<uint32_t> direct = lgc_callees(lua_b);
    for (uint32_t fn : direct)
        add_func(fn);
    // Only expand the direct callees that passed the size filter, like the helper.
    std::vector<uint32_t> expanded = funcs;
    for (uint32_t fn : expanded)
        for (uint32_t callee : lgc_callees(fn))
            add_func(callee);

    for (uint32_t fn : funcs) {
        std::vector<LgcInsn> ins = lgc_disasm(fn);
        if (ins.empty())
            continue;
        std::vector<LgcReadCount> reads;
        for (const LgcInsn& in : ins) {
            if (in.insn.mnemonic != ZYDIS_MNEMONIC_MOV && in.insn.mnemonic != ZYDIS_MNEMONIC_MOVSXD)
                continue;
            if (in.insn.operand_count_visible < 2)
                continue;
            if (in.ops[0].type != ZYDIS_OPERAND_TYPE_REGISTER)
                continue;
            if (in.ops[1].type != ZYDIS_OPERAND_TYPE_MEMORY)
                continue;
            ZydisRegister base = ZYDIS_REGISTER_NONE;
            int64_t disp = 0;
            if (!lgc_simple_mem(in.ops[1], base, disp, true))
                continue;
            if (disp < 0x20 || disp > 0x400 || (disp % 4) != 0)
                continue;
            bool hit = false;
            for (LgcReadCount& rc : reads) {
                if (lgc_same_reg(rc.base, base) && rc.disp == disp) {
                    rc.count++;
                    hit = true;
                    break;
                }
            }
            if (!hit)
                reads.push_back({ lgc_reg_root(base), disp, 1 });
        }

        int func_score = -1;
        int64_t func_disp = 0;
        for (const LgcReadCount& rc : reads) {
            if (rc.count < 2)
                continue;
            int count2 = 0;
            for (const LgcReadCount& other : reads) {
                if (lgc_same_reg(other.base, rc.base) && other.disp == rc.disp + 8)
                    count2 = other.count;
            }
            if (count2 < 2)
                continue;
            int score = std::min(rc.count, count2) * 8 + rc.count + count2;
            if (score > func_score) {
                func_score = score;
                func_disp = rc.disp;
            }
        }
        if (func_score < 0)
            continue;

        // A resize helper also writes the size field explicitly.
        bool has_store = false;
        for (const LgcInsn& in : ins) {
            if (in.insn.mnemonic != ZYDIS_MNEMONIC_MOV || in.insn.operand_count_visible < 2)
                continue;
            if (in.ops[0].type != ZYDIS_OPERAND_TYPE_MEMORY)
                continue;
            ZydisRegister base = ZYDIS_REGISTER_NONE;
            int64_t disp = 0;
            if (!lgc_simple_mem(in.ops[0], base, disp, true))
                continue;
            if (disp != func_disp)
                continue;
            if (in.ops[0].size != 32 && in.ops[0].size != 64)
                continue;
            if (in.ops[1].type != ZYDIS_OPERAND_TYPE_REGISTER && in.ops[1].type != ZYDIS_OPERAND_TYPE_IMMEDIATE)
                continue;
            has_store = true;
            break;
        }
        if (has_store)
            func_score += 50;

        if (!best.found || func_score > best.score) {
            best.found = true;
            best.size_off = (uint32_t)func_disp;
            best.hash_off = (uint32_t)(func_disp + 8);
            best.score = func_score;
        }
    }
    return best;
}

void resolve_luau_gc_globals() {
    const LgcNewstate ns = lgc_find_newstate();
    if (ns.l_global)
        add_offset("LuaState", "Global", ns.l_global);
    if (ns.gcpause)
        add_offset("LuauGlobal", "gcpause", ns.gcpause);
    if (ns.gcstepmul)
        add_offset("LuauGlobal", "gcstepmul", ns.gcstepmul);
    if (ns.gcstepsize)
        add_offset("LuauGlobal", "gcstepsize", ns.gcstepsize);
    if (ns.mainthread)
        add_offset("LuauGlobal", "mainthread", ns.mainthread);

    const uint32_t lua_b = lgc_find_lua_b();
    if (!lua_b)
        return;
    const uint32_t fullgc = lgc_find_fullgc(lua_b);

    LgcStepCandidate step = lgc_find_step(lua_b, ns.l_global, 0);
    LgcByteFields bytes = lgc_find_gc_bytes(lua_b, fullgc, step.found ? step.fn : 0);
    if (bytes.has_state) {
        // Refine with the discovered gcstate byte reference as the bonus.
        LgcStepCandidate refined = lgc_find_step(lua_b, ns.l_global, bytes.gcstate);
        if (refined.found)
            step = refined;
    }

    if (step.found) {
        add_offset("LuauGlobal", "GCthreshold", step.threshold);
        add_offset("LuauGlobal", "totalbytes", step.totalbytes);
    }
    if (bytes.has_state)
        add_offset("LuauGlobal", "gcstate", bytes.gcstate);
    if (bytes.has_white)
        add_offset("LuauGlobal", "currentwhite", bytes.currentwhite);

    LgcLists lists = lgc_find_lists(fullgc, bytes.has_state ? bytes.gcstate : 0);
    if (lists.found) {
        add_offset("LuauGlobal", "gray", lists.gray);
        add_offset("LuauGlobal", "weak", lists.weak);
        add_offset("LuauGlobal", "grayagain", lists.grayagain);
    }

    LgcStrt strt = lgc_find_strt(lua_b);
    if (strt.found) {
        add_offset("LuauGlobal", "strt_size", strt.size_off);
        add_offset("LuauGlobal", "strt_hash", strt.hash_off);
    }
}
