#include "resolve/resolve-luau-gc/luau_gc_objects.h"
#include "code/scan-lea-refs/scan_lea_refs.h"
#include "core/add-offset/add_offset.h"
#include "resolve/resolve-luau-gc/luau_gc_util.h"
#include <algorithm>
#include <cstdint>
#include <vector>

// Derives LuauObject / LuauGlobal::dummynode fields from the GC code:
//  * mark/traverse function: header (tt, marked), table fields (table_node,
//    table_gclist, table_lsz, table_sizearray);
//  * atomic / gray-list walk function: table_array, tv_tt, node_keytt,
//    node_key, node_size (fallback for table fields);
//  * string intern helper: string_len, string_data;
//  * table creation code: dummynode.
// Only discovered values are emitted. The live heap fallbacks in
// resolve_luau_page() and resolve_dummynode() stay as backstop.

namespace {

uint8_t imm8(const ZydisDecodedOperand& op) {
    return (uint8_t)(op.imm.value.u & 0xFF);
}

int64_t mem_disp(const ZydisDecodedOperand& op) {
    return op.mem.disp.has_displacement ? op.mem.disp.value : 0;
}

bool is_gpr_base(ZydisRegister r) {
    ZydisRegister b = lgc_reg_root(r);
    return b != ZYDIS_REGISTER_NONE && b != ZYDIS_REGISTER_RSP && b != ZYDIS_REGISTER_RBP && b != ZYDIS_REGISTER_RIP;
}

bool section_has(const char* name, uint32_t rva, uint32_t len) {
    uint32_t s = 0, sz = 0;
    return lgc_section(name, s, sz) && rva >= s && (uint64_t)rva + len <= (uint64_t)s + sz;
}

bool zero_data32(uint32_t rva) {
    if (!section_has(".rdata", rva, 32) && !section_has(".data", rva, 32))
        return false;
    return lgc_zero(rva, 32);
}

// Target RVA of a RIP-relative memory operand, or false when there is none.
bool riprel_target(const LgcInsn& in, uint32_t& out) {
    for (uint8_t o = 0; o < in.insn.operand_count_visible && o < ZYDIS_MAX_OPERAND_COUNT; o++) {
        const ZydisDecodedOperand& op = in.ops[o];
        if (op.type != ZYDIS_OPERAND_TYPE_MEMORY || op.mem.base != ZYDIS_REGISTER_RIP)
            continue;
        if (in.insn.length < 4)
            return false;
        int32_t rel = (int32_t)lgc_u32(in.rva + in.insn.length - 4);
        out = (uint32_t)((int64_t)in.rva + (int64_t)in.insn.length + (int64_t)rel);
        return true;
    }
    return false;
}

bool same_reg_pair(const ZydisDecodedOperand& memOp, ZydisRegister a, ZydisRegister b) {
    if (memOp.type != ZYDIS_OPERAND_TYPE_MEMORY)
        return false;
    ZydisRegister x = lgc_reg_root(memOp.mem.base);
    ZydisRegister y = lgc_reg_root(memOp.mem.index);
    return (lgc_same_reg(x, a) && lgc_same_reg(y, b)) || (lgc_same_reg(x, b) && lgc_same_reg(y, a));
}

// Direct callees of luaB_collectgarbage and luaC_fullgc plus their callees
// (bounded depth) hold every GC worker: mark, atomic, sweep and string code.
std::vector<uint32_t> gc_candidates(uint32_t lua_b, uint32_t fullgc) {
    std::vector<uint32_t> out;
    struct Item {
        uint32_t fn;
        int depth;
    };
    std::vector<Item> q;
    auto add = [&](uint32_t f) {
        if (!f || !lgc_in_text(f))
            return false;
        if (std::find(out.begin(), out.end(), f) != out.end())
            return false;
        out.push_back(f);
        return true;
    };
    if (add(lua_b))
        q.push_back({ lua_b, 0 });
    if (add(fullgc))
        q.push_back({ fullgc, 0 });
    for (uint32_t c : lgc_callees(lua_b)) {
        if (add(c))
            q.push_back({ c, 1 });
    }
    for (size_t qi = 0; qi < q.size() && out.size() < 400; qi++) {
        if (q[qi].depth >= 3)
            continue;
        uint32_t sz = lgc_func_size(q[qi].fn);
        if (!sz || sz > 0x6000)
            continue;
        for (uint32_t c : lgc_callees(q[qi].fn)) {
            if (add(c))
                q.push_back({ c, q[qi].depth + 1 });
        }
    }
    return out;
}

// Table lsize + sizearray pattern: movzx e, byte [obj+lsz]; mov e2, 1;
// shl e2, cl; movsxd r, dword [obj+sizearray].
struct LszInfo {
    bool has_lsz = false;
    bool has_sizearray = false;
    uint32_t lsz = 0;
    uint32_t sizearray = 0;
};

LszInfo find_lsz_sizearray(const std::vector<LgcInsn>& ins, ZydisRegister obj, bool filterObj) {
    LszInfo res;
    for (size_t i = 0; i < ins.size(); i++) {
        const LgcInsn& a = ins[i];
        if (a.insn.mnemonic != ZYDIS_MNEMONIC_MOVZX || a.insn.operand_count_visible < 2)
            continue;
        if (a.ops[0].type != ZYDIS_OPERAND_TYPE_REGISTER || a.ops[1].type != ZYDIS_OPERAND_TYPE_MEMORY)
            continue;
        if (a.ops[1].size != 8 || a.ops[1].mem.index != ZYDIS_REGISTER_NONE)
            continue;
        if (!is_gpr_base(a.ops[1].mem.base))
            continue;
        if (filterObj && !lgc_same_reg(a.ops[1].mem.base, obj))
            continue;
        int64_t dl = mem_disp(a.ops[1]);
        if (dl <= 0 || dl > 16)
            continue;
        ZydisRegister countReg = lgc_reg_root(a.ops[0].reg.value);
        ZydisRegister base = lgc_reg_root(a.ops[1].mem.base);
        bool pair = false;
        for (size_t j = i + 1; j < ins.size() && j <= i + 6 && !pair; j++) {
            const LgcInsn& b = ins[j];
            if (b.insn.mnemonic != ZYDIS_MNEMONIC_MOV || b.insn.operand_count_visible < 2)
                continue;
            if (b.ops[0].type != ZYDIS_OPERAND_TYPE_REGISTER || b.ops[1].type != ZYDIS_OPERAND_TYPE_IMMEDIATE)
                continue;
            if (b.ops[1].imm.value.u != 1)
                continue;
            ZydisRegister oneReg = lgc_reg_root(b.ops[0].reg.value);
            for (size_t k = j + 1; k < ins.size() && k <= i + 10; k++) {
                const LgcInsn& c = ins[k];
                if (c.insn.mnemonic != ZYDIS_MNEMONIC_SHL || c.insn.operand_count_visible < 2)
                    continue;
                if (c.ops[0].type != ZYDIS_OPERAND_TYPE_REGISTER || c.ops[1].type != ZYDIS_OPERAND_TYPE_REGISTER)
                    continue;
                if (lgc_same_reg(c.ops[0].reg.value, oneReg) && lgc_same_reg(c.ops[1].reg.value, countReg)) {
                    pair = true;
                    break;
                }
            }
        }
        if (!pair)
            continue;
        int64_t size_array = 0;
        bool has_sa = false;
        for (size_t j = i + 1; j < ins.size() && j <= i + 22; j++) {
            const LgcInsn& b = ins[j];
            if (b.insn.mnemonic != ZYDIS_MNEMONIC_MOVSXD || b.insn.operand_count_visible < 2)
                continue;
            if (b.ops[0].type != ZYDIS_OPERAND_TYPE_REGISTER || b.ops[1].type != ZYDIS_OPERAND_TYPE_MEMORY)
                continue;
            if (b.ops[1].size != 32 || b.ops[1].mem.index != ZYDIS_REGISTER_NONE)
                continue;
            if (!lgc_same_reg(b.ops[1].mem.base, base))
                continue;
            int64_t d = mem_disp(b.ops[1]);
            if (d > 0 && d < 0x40 && d != dl) {
                size_array = d;
                has_sa = true;
                break;
            }
        }
        if (!res.has_lsz) {
            res.has_lsz = true;
            res.lsz = (uint32_t)dl;
        }
        if (has_sa) {
            res.has_sizearray = true;
            res.sizearray = (uint32_t)size_array;
            return res;
        }
    }
    return res;
}

struct MarkInfo {
    int score = 0;
    bool has_tt = false;
    bool has_marked = false;
    bool has_switch = false;
    uint32_t tt = 0;
    uint32_t marked = 0;
    bool has_node = false;
    bool has_gclist = false;
    uint32_t table_node = 0;
    uint32_t table_gclist = 0;
    bool has_lsz = false;
    bool has_sizearray = false;
    uint32_t table_lsz = 0;
    uint32_t table_sizearray = 0;
};

// Mark/traverse: switch on byte [obj] (tags start at 6), marks the object at
// byte [obj+marked], and has a table case with dummynode compare and the
// lsize shift.
MarkInfo analyze_mark(const std::vector<LgcInsn>& ins) {
    MarkInfo info;
    ZydisRegister obj = ZYDIS_REGISTER_NONE;
    ZydisRegister ttReg = ZYDIS_REGISTER_NONE;
    int headIdx = -1;

    for (size_t i = 0; i < ins.size() && !info.has_tt; i++) {
        const LgcInsn& in = ins[i];
        if (in.insn.mnemonic != ZYDIS_MNEMONIC_MOVZX || in.insn.operand_count_visible < 2)
            continue;
        if (in.ops[0].type != ZYDIS_OPERAND_TYPE_REGISTER || in.ops[1].type != ZYDIS_OPERAND_TYPE_MEMORY)
            continue;
        if (in.ops[1].size != 8 || in.ops[1].mem.index != ZYDIS_REGISTER_NONE)
            continue;
        if (!is_gpr_base(in.ops[1].mem.base) || mem_disp(in.ops[1]) != 0)
            continue;
        ZydisRegister o = lgc_reg_root(in.ops[1].mem.base);
        for (size_t j = i + 1; j < ins.size() && j <= i + 8; j++) {
            const LgcInsn& m = ins[j];
            if (m.insn.operand_count_visible < 2)
                continue;
            if (m.ops[0].type != ZYDIS_OPERAND_TYPE_MEMORY || m.ops[0].size != 8)
                continue;
            if (m.ops[0].mem.index != ZYDIS_REGISTER_NONE || !lgc_same_reg(m.ops[0].mem.base, o))
                continue;
            if (m.ops[1].type != ZYDIS_OPERAND_TYPE_IMMEDIATE)
                continue;
            int64_t d = mem_disp(m.ops[0]);
            if (d <= 0 || d > 8)
                continue;
            bool hit = false;
            if (m.insn.mnemonic == ZYDIS_MNEMONIC_OR && imm8(m.ops[1]) == 4)
                hit = true;
            if (m.insn.mnemonic == ZYDIS_MNEMONIC_AND && (imm8(m.ops[1]) == 0xFB || imm8(m.ops[1]) == 0xFC))
                hit = true;
            if (hit) {
                info.has_tt = true;
                info.tt = 0;
                info.has_marked = true;
                info.marked = (uint32_t)d;
                obj = o;
                ttReg = lgc_reg_root(in.ops[0].reg.value);
                headIdx = (int)i;
                break;
            }
        }
    }
    if (!info.has_tt)
        return info;

    // Tag switch: add reg, -6; cmp reg, 8 (same register that loaded tt).
    if (headIdx >= 0) {
        for (size_t j = (size_t)headIdx + 1; j < ins.size() && j <= (size_t)headIdx + 16; j++) {
            const LgcInsn& m = ins[j];
            if (m.insn.mnemonic != ZYDIS_MNEMONIC_ADD || m.insn.operand_count_visible < 2)
                continue;
            if (!lgc_op_reg(m.ops[0], ttReg) || m.ops[1].type != ZYDIS_OPERAND_TYPE_IMMEDIATE)
                continue;
            int64_t v = (int64_t)(int32_t)(uint32_t)m.ops[1].imm.value.u;
            if (v >= 0)
                continue;
            for (size_t k = j + 1; k < ins.size() && k <= j + 4; k++) {
                const LgcInsn& c = ins[k];
                if (c.insn.mnemonic != ZYDIS_MNEMONIC_CMP || c.insn.operand_count_visible < 2)
                    continue;
                if (lgc_op_reg(c.ops[0], ttReg) && c.ops[1].type == ZYDIS_OPERAND_TYPE_IMMEDIATE) {
                    info.has_switch = true;
                    break;
                }
            }
            if (info.has_switch)
                break;
        }
    }

    // Dummy node compare: lea r, [zero32]; cmp [obj+table_node], r.
    int dummyIdx = -1;
    for (size_t i = 0; i < ins.size() && !info.has_node; i++) {
        const LgcInsn& in = ins[i];
        if (in.insn.mnemonic != ZYDIS_MNEMONIC_LEA || in.insn.operand_count_visible < 2)
            continue;
        if (in.ops[0].type != ZYDIS_OPERAND_TYPE_REGISTER)
            continue;
        uint32_t tgt = 0;
        if (!riprel_target(in, tgt) || !zero_data32(tgt))
            continue;
        ZydisRegister dst = lgc_reg_root(in.ops[0].reg.value);
        for (size_t j = i + 1; j < ins.size() && j <= i + 6; j++) {
            const LgcInsn& c = ins[j];
            if (c.insn.mnemonic != ZYDIS_MNEMONIC_CMP || c.insn.operand_count_visible < 2)
                continue;
            if (c.ops[0].type != ZYDIS_OPERAND_TYPE_MEMORY || c.ops[1].type != ZYDIS_OPERAND_TYPE_REGISTER)
                continue;
            if (c.ops[0].mem.index != ZYDIS_REGISTER_NONE)
                continue;
            if (!lgc_same_reg(c.ops[0].mem.base, obj) || !lgc_same_reg(c.ops[1].reg.value, dst))
                continue;
            int64_t dn = mem_disp(c.ops[0]);
            if (dn <= 0 || dn > 0x100)
                continue;
            info.has_node = true;
            info.table_node = (uint32_t)dn;
            dummyIdx = (int)j;
            break;
        }
    }

    // table_gclist: mov r, [obj+d]; mov [other+d2], r before the dummy compare.
    if (dummyIdx > 0) {
        int lo = dummyIdx - 24;
        if (lo < 0)
            lo = 0;
        int bestLoad = -1;
        uint32_t bestDisp = 0;
        for (int k = lo; k < dummyIdx; k++) {
            const LgcInsn& in = ins[(size_t)k];
            if (in.insn.mnemonic != ZYDIS_MNEMONIC_MOV || in.insn.operand_count_visible < 2)
                continue;
            if (in.ops[0].type != ZYDIS_OPERAND_TYPE_REGISTER || in.ops[1].type != ZYDIS_OPERAND_TYPE_MEMORY)
                continue;
            if (in.ops[1].size != 64 || in.ops[1].mem.index != ZYDIS_REGISTER_NONE)
                continue;
            if (!lgc_same_reg(in.ops[1].mem.base, obj))
                continue;
            int64_t d = mem_disp(in.ops[1]);
            if (d <= 0 || d > 0x80 || (info.has_node && d == (int64_t)info.table_node))
                continue;
            ZydisRegister r = lgc_reg_root(in.ops[0].reg.value);
            for (int m = k + 1; m < dummyIdx && m <= k + 10; m++) {
                const LgcInsn& st = ins[(size_t)m];
                if (st.insn.mnemonic != ZYDIS_MNEMONIC_MOV || st.insn.operand_count_visible < 2)
                    continue;
                if (st.ops[0].type != ZYDIS_OPERAND_TYPE_MEMORY || st.ops[0].size != 64)
                    continue;
                if (st.ops[0].mem.index != ZYDIS_REGISTER_NONE || st.ops[1].type != ZYDIS_OPERAND_TYPE_REGISTER)
                    continue;
                if (!lgc_same_reg(st.ops[1].reg.value, r))
                    continue;
                if (lgc_same_reg(st.ops[0].mem.base, obj))
                    continue;
                int64_t d2 = mem_disp(st.ops[0]);
                if (d2 < 0 || d2 > 0x100)
                    continue;
                bestLoad = k;
                bestDisp = (uint32_t)d;
            }
        }
        if (bestLoad >= 0) {
            info.has_gclist = true;
            info.table_gclist = bestDisp;
        }
    }

    LszInfo lr = find_lsz_sizearray(ins, obj, true);
    if (lr.has_lsz) {
        info.has_lsz = true;
        info.table_lsz = lr.lsz;
    }
    if (lr.has_sizearray) {
        info.has_sizearray = true;
        info.table_sizearray = lr.sizearray;
    }

    info.score = (info.has_tt ? 2 : 0) + (info.has_marked ? 2 : 0) + (info.has_switch ? 2 : 0) +
                 (info.has_node ? 3 : 0) + (info.has_gclist ? 1 : 0) + (lr.has_lsz ? 2 : 0) +
                 (lr.has_sizearray ? 2 : 0);
    return info;
}

struct AtomicInfo {
    int score = 0;
    bool has_node = false;
    uint32_t table_node = 0;
    bool has_array = false;
    bool has_tvtt = false;
    uint32_t table_array = 0;
    uint32_t tv_tt = 0;
    bool has_keytt = false;
    bool has_key = false;
    bool has_nodesize = false;
    uint32_t node_keytt = 0;
    uint32_t node_key = 0;
    uint32_t node_size = 0;
    LszInfo lsz;
};

// Atomic / gray-list walk: table array walk (mov r, [table+array];
// cmp dword [idx+r+tv_tt], tag) and hash node walk (mov e, [idx+node+keytt];
// and e, 0xF; cmp al, 5; mov r, [idx+node+key]).
AtomicInfo analyze_atomic(const std::vector<LgcInsn>& ins) {
    AtomicInfo res;
    for (size_t i = 0; i < ins.size(); i++) {
        const LgcInsn& in = ins[i];
        if (in.insn.mnemonic != ZYDIS_MNEMONIC_MOV || in.insn.operand_count_visible < 2)
            continue;
        if (in.ops[0].type != ZYDIS_OPERAND_TYPE_REGISTER || in.ops[0].size != 32)
            continue;
        if (in.ops[1].type != ZYDIS_OPERAND_TYPE_MEMORY || in.ops[1].size != 32)
            continue;
        const ZydisDecodedOperand& mem = in.ops[1];
        if (!is_gpr_base(mem.mem.base) || !is_gpr_base(mem.mem.index))
            continue;
        int64_t dk = mem_disp(mem);
        if (dk < 4 || dk > 0x3c || (dk & 3))
            continue;
        ZydisRegister dst = lgc_reg_root(in.ops[0].reg.value);
        bool tag_check = false;
        for (size_t j = i + 1; j < ins.size() && j <= i + 5; j++) {
            const LgcInsn& a = ins[j];
            if (a.insn.mnemonic != ZYDIS_MNEMONIC_AND || a.insn.operand_count_visible < 2)
                continue;
            if (a.ops[0].type != ZYDIS_OPERAND_TYPE_REGISTER || a.ops[1].type != ZYDIS_OPERAND_TYPE_IMMEDIATE)
                continue;
            if (!lgc_same_reg(a.ops[0].reg.value, dst) || imm8(a.ops[1]) != 0x0F)
                continue;
            for (size_t k = j + 1; k < ins.size() && k <= j + 5; k++) {
                const LgcInsn& c = ins[k];
                if (c.insn.mnemonic != ZYDIS_MNEMONIC_CMP || c.insn.operand_count_visible < 2)
                    continue;
                if (c.ops[0].type != ZYDIS_OPERAND_TYPE_REGISTER || c.ops[1].type != ZYDIS_OPERAND_TYPE_IMMEDIATE)
                    continue;
                if (!lgc_same_reg(c.ops[0].reg.value, dst))
                    continue;
                uint8_t v = imm8(c.ops[1]);
                if (v >= 4 && v <= 8) {
                    tag_check = true;
                    break;
                }
            }
            if (tag_check)
                break;
        }
        if (!tag_check)
            continue;

        ZydisRegister rA = lgc_reg_root(mem.mem.base);
        ZydisRegister rB = lgc_reg_root(mem.mem.index);

        // Node base pointer: nearest preceding mov reg, [table+disp] where reg
        // is one of the two registers of the indexed keytt access.
        ZydisRegister nodeReg = ZYDIS_REGISTER_NONE;
        int64_t dn = -1;
        for (int k = (int)i - 1; k >= 0 && k >= (int)i - 25; k--) {
            const LgcInsn& m = ins[(size_t)k];
            if (m.insn.mnemonic != ZYDIS_MNEMONIC_MOV || m.insn.operand_count_visible < 2)
                continue;
            if (m.ops[0].type != ZYDIS_OPERAND_TYPE_REGISTER || m.ops[1].type != ZYDIS_OPERAND_TYPE_MEMORY)
                continue;
            if (m.ops[1].size != 64 || m.ops[1].mem.index != ZYDIS_REGISTER_NONE)
                continue;
            if (!is_gpr_base(m.ops[1].mem.base))
                continue;
            ZydisRegister rd = lgc_reg_root(m.ops[0].reg.value);
            if (!lgc_same_reg(rd, rA) && !lgc_same_reg(rd, rB))
                continue;
            int64_t d = mem_disp(m.ops[1]);
            if (d <= 0 || d > 0x100)
                continue;
            nodeReg = rd;
            dn = d;
            break;
        }
        if (dn > 0 && !res.has_keytt) {
            res.has_keytt = true;
            res.node_keytt = (uint32_t)dk;
        }
        if (dn > 0 && !res.has_node) {
            res.has_node = true;
            res.table_node = (uint32_t)dn;
        }

        // node_key: 64-bit load from the same indexed pair right after the tag
        // check (the key TValue pointer sits before the key tag).
        if (dn > 0 && !res.has_key) {
            for (size_t j = i + 1; j < ins.size() && j <= i + 10; j++) {
                const LgcInsn& m = ins[j];
                if (m.insn.mnemonic != ZYDIS_MNEMONIC_MOV || m.insn.operand_count_visible < 2)
                    continue;
                if (m.ops[0].type != ZYDIS_OPERAND_TYPE_REGISTER || m.ops[1].type != ZYDIS_OPERAND_TYPE_MEMORY)
                    continue;
                if (m.ops[1].size != 64 || !is_gpr_base(m.ops[1].mem.base) || !is_gpr_base(m.ops[1].mem.index))
                    continue;
                if (!same_reg_pair(m.ops[1], rA, rB))
                    continue;
                int64_t d = mem_disp(m.ops[1]);
                if (d < 0 || d > 0x3c || d == dk)
                    continue;
                res.has_key = true;
                res.node_key = (uint32_t)d;
                break;
            }
        }

        // node_size: loop offset register is the other register of the pair;
        // "shl reg, k" followed by "lea reg, [reg - (1<<k)]".
        if (dn > 0 && !res.has_nodesize) {
            ZydisRegister loopReg = lgc_same_reg(nodeReg, rA) ? rB : rA;
            for (int pass = 0; pass < 2 && !res.has_nodesize; pass++) {
                int k = pass == 0 ? (int)i - 1 : (int)i + 1;
                int end = pass == 0 ? std::max(0, (int)i - 25) : std::min((int)ins.size() - 1, (int)i + 25);
                int step = pass == 0 ? -1 : 1;
                while (pass == 0 ? (k >= end) : (k <= end)) {
                    const LgcInsn& m = ins[(size_t)k];
                    k += step;
                    if (m.insn.mnemonic != ZYDIS_MNEMONIC_LEA || m.insn.operand_count_visible < 2)
                        continue;
                    if (m.ops[0].type != ZYDIS_OPERAND_TYPE_REGISTER || m.ops[1].type != ZYDIS_OPERAND_TYPE_MEMORY)
                        continue;
                    const ZydisDecodedOperand& mm = m.ops[1];
                    if (mm.mem.index != ZYDIS_REGISTER_NONE || !mm.mem.disp.has_displacement)
                        continue;
                    if (!lgc_same_reg(mm.mem.base, loopReg) || !lgc_same_reg(m.ops[0].reg.value, loopReg))
                        continue;
                    int64_t dd = -mm.mem.disp.value;
                    if (dd != 0x10 && dd != 0x20 && dd != 0x40)
                        continue;
                    int cur = k - step;
                    int lo = std::max(0, cur - 10);
                    int hi = std::min((int)ins.size() - 1, cur + 10);
                    for (int t = lo; t <= hi; t++) {
                        const LgcInsn& sh = ins[(size_t)t];
                        if (sh.insn.mnemonic != ZYDIS_MNEMONIC_SHL || sh.insn.operand_count_visible < 2)
                            continue;
                        if (sh.ops[0].type != ZYDIS_OPERAND_TYPE_REGISTER || sh.ops[1].type != ZYDIS_OPERAND_TYPE_IMMEDIATE)
                            continue;
                        if (!lgc_same_reg(sh.ops[0].reg.value, loopReg))
                            continue;
                        int64_t cnt = sh.ops[1].imm.value.u & 0x3F;
                        if (cnt >= 1 && cnt <= 8 && ((int64_t)1 << cnt) == dd) {
                            res.has_nodesize = true;
                            res.node_size = (uint32_t)dd;
                            break;
                        }
                    }
                    if (res.has_nodesize)
                        break;
                }
            }
        }
    }

    // Array walk: mov r, [table+array]; cmp dword [idx+r+tv_tt], tag.
    for (size_t i = 0; i < ins.size() && !res.has_array; i++) {
        const LgcInsn& in = ins[i];
        if (in.insn.mnemonic != ZYDIS_MNEMONIC_CMP || in.insn.operand_count_visible < 2)
            continue;
        if (in.ops[0].type != ZYDIS_OPERAND_TYPE_MEMORY || in.ops[0].size != 32)
            continue;
        if (in.ops[1].type != ZYDIS_OPERAND_TYPE_IMMEDIATE)
            continue;
        const ZydisDecodedOperand& mem = in.ops[0];
        if (!is_gpr_base(mem.mem.base) || !is_gpr_base(mem.mem.index))
            continue;
        int64_t dt = mem_disp(mem);
        if (dt < 0 || dt > 0x20)
            continue;
        uint8_t tag = imm8(in.ops[1]);
        if (tag < 5 || tag > 8)
            continue;
        ZydisRegister rA = lgc_reg_root(mem.mem.base);
        ZydisRegister rB = lgc_reg_root(mem.mem.index);
        int64_t da = -1;
        for (int k = (int)i - 1; k >= 0 && k >= (int)i - 25; k--) {
            const LgcInsn& m = ins[(size_t)k];
            if (m.insn.mnemonic != ZYDIS_MNEMONIC_MOV || m.insn.operand_count_visible < 2)
                continue;
            if (m.ops[0].type != ZYDIS_OPERAND_TYPE_REGISTER || m.ops[1].type != ZYDIS_OPERAND_TYPE_MEMORY)
                continue;
            if (m.ops[1].size != 64 || m.ops[1].mem.index != ZYDIS_REGISTER_NONE)
                continue;
            if (!is_gpr_base(m.ops[1].mem.base))
                continue;
            ZydisRegister rd = lgc_reg_root(m.ops[0].reg.value);
            if (!lgc_same_reg(rd, rA) && !lgc_same_reg(rd, rB))
                continue;
            int64_t d = mem_disp(m.ops[1]);
            if (d > 0 && d <= 0x100) {
                da = d;
                break;
            }
        }
        if (da <= 0)
            continue;
        if (res.has_node && (uint32_t)da == res.table_node)
            continue;
        res.has_array = true;
        res.table_array = (uint32_t)da;
        res.has_tvtt = true;
        res.tv_tt = (uint32_t)dt;
    }

    // Fallback for tv_tt when the array walk did not give it: most common
    // dword TValue tag compare in this function.
    if (!res.has_tvtt) {
        std::vector<uint32_t> votes(0x21, 0);
        for (const LgcInsn& in : ins) {
            if (in.insn.mnemonic != ZYDIS_MNEMONIC_CMP || in.insn.operand_count_visible < 2)
                continue;
            if (in.ops[0].type != ZYDIS_OPERAND_TYPE_MEMORY || in.ops[0].size != 32)
                continue;
            if (in.ops[1].type != ZYDIS_OPERAND_TYPE_IMMEDIATE)
                continue;
            if (!is_gpr_base(in.ops[0].mem.base) || (in.ops[0].mem.index != ZYDIS_REGISTER_NONE && !is_gpr_base(in.ops[0].mem.index)))
                continue;
            int64_t dt = mem_disp(in.ops[0]);
            uint8_t tag = imm8(in.ops[1]);
            if (dt >= 0 && dt <= 0x20 && tag >= 5 && tag <= 8)
                votes[(size_t)dt]++;
        }
        uint32_t best = 0, bestCount = 0;
        for (uint32_t d = 0; d < votes.size(); d++) {
            if (votes[d] > bestCount) {
                bestCount = votes[d];
                best = d;
            }
        }
        if (bestCount > 0) {
            res.has_tvtt = true;
            res.tv_tt = best;
        }
    }

    res.lsz = find_lsz_sizearray(ins, ZYDIS_REGISTER_NONE, false);
    res.score = (res.has_keytt ? 2 : 0) + (res.has_node ? 2 : 0) + (res.has_key ? 2 : 0) +
                (res.has_nodesize ? 2 : 0) + (res.has_array ? 2 : 0) + (res.has_tvtt ? 1 : 0) +
                (res.lsz.has_lsz ? 1 : 0);
    return res;
}

// String intern: mov e, dword [str+len]; cmp ...; lea data, [str+len+4].
int scan_string_fields(const std::vector<LgcInsn>& ins, uint32_t& len, uint32_t& data) {
    int hits = 0;
    for (size_t i = 0; i < ins.size(); i++) {
        const LgcInsn& a = ins[i];
        if (a.insn.mnemonic != ZYDIS_MNEMONIC_MOV || a.insn.operand_count_visible < 2)
            continue;
        if (a.ops[0].type != ZYDIS_OPERAND_TYPE_REGISTER || a.ops[0].size != 32)
            continue;
        if (a.ops[1].type != ZYDIS_OPERAND_TYPE_MEMORY || a.ops[1].size != 32)
            continue;
        if (a.ops[1].mem.index != ZYDIS_REGISTER_NONE || !is_gpr_base(a.ops[1].mem.base))
            continue;
        int64_t dl = mem_disp(a.ops[1]);
        if (dl < 4 || dl > 0x40 || (dl & 3))
            continue;
        ZydisRegister valReg = lgc_reg_root(a.ops[0].reg.value);
        ZydisRegister base = lgc_reg_root(a.ops[1].mem.base);
        int cmpIdx = -1;
        for (size_t j = i + 1; j < ins.size() && j <= i + 8; j++) {
            const LgcInsn& c = ins[j];
            if (c.insn.mnemonic != ZYDIS_MNEMONIC_CMP || c.insn.operand_count_visible < 2)
                continue;
            bool uses = (c.ops[0].type == ZYDIS_OPERAND_TYPE_REGISTER && lgc_same_reg(c.ops[0].reg.value, valReg)) ||
                        (c.ops[1].type == ZYDIS_OPERAND_TYPE_REGISTER && lgc_same_reg(c.ops[1].reg.value, valReg));
            if (uses) {
                cmpIdx = (int)j;
                break;
            }
        }
        if (cmpIdx < 0)
            continue;
        for (size_t j = (size_t)cmpIdx + 1; j < ins.size() && j <= i + 10; j++) {
            const LgcInsn& l = ins[j];
            if (l.insn.mnemonic != ZYDIS_MNEMONIC_LEA || l.insn.operand_count_visible < 2)
                continue;
            if (l.ops[0].type != ZYDIS_OPERAND_TYPE_REGISTER || l.ops[1].type != ZYDIS_OPERAND_TYPE_MEMORY)
                continue;
            if (l.ops[1].mem.index != ZYDIS_REGISTER_NONE || !lgc_same_reg(l.ops[1].mem.base, base))
                continue;
            if (mem_disp(l.ops[1]) != dl + 4)
                continue;
            len = (uint32_t)dl;
            data = (uint32_t)(dl + 4);
            hits++;
            break;
        }
    }
    return hits;
}

// Table creation evidence: "mov byte [table], 6" and "mov [table+0x20], dummy"
// shortly after the lea of the 32 byte zero block.
bool dummy_evidence(uint32_t target, const std::vector<uint32_t>& sites) {
    int checked = 0;
    for (uint32_t site : sites) {
        if (checked >= 12)
            break;
        uint32_t fn = lgc_func_start(site);
        if (!fn)
            continue;
        std::vector<LgcInsn> ins = lgc_disasm(fn);
        int idx = -1;
        for (size_t k = 0; k < ins.size(); k++) {
            if (ins[k].rva == site) {
                idx = (int)k;
                break;
            }
        }
        if (idx < 0 || ins[(size_t)idx].insn.mnemonic != ZYDIS_MNEMONIC_LEA)
            continue;
        uint32_t t = 0;
        if (!riprel_target(ins[(size_t)idx], t) || t != target)
            continue;
        if (ins[(size_t)idx].ops[0].type != ZYDIS_OPERAND_TYPE_REGISTER)
            continue;
        checked++;
        ZydisRegister dst = lgc_reg_root(ins[(size_t)idx].ops[0].reg.value);
        ZydisRegister table = ZYDIS_REGISTER_NONE;
        bool tag = false;
        size_t hi = std::min<size_t>(ins.size(), (size_t)idx + 51);
        for (size_t j = (size_t)idx + 1; j < hi; j++) {
            const LgcInsn& in = ins[j];
            if (in.insn.mnemonic != ZYDIS_MNEMONIC_MOV || in.insn.operand_count_visible < 2)
                continue;
            if (in.ops[0].type != ZYDIS_OPERAND_TYPE_MEMORY)
                continue;
            if (in.ops[0].mem.index != ZYDIS_REGISTER_NONE || !is_gpr_base(in.ops[0].mem.base))
                continue;
            int64_t d = mem_disp(in.ops[0]);
            if (!tag) {
                if (in.ops[0].size == 8 && d == 0 &&
                    in.ops[1].type == ZYDIS_OPERAND_TYPE_IMMEDIATE && imm8(in.ops[1]) == 6) {
                    table = lgc_reg_root(in.ops[0].mem.base);
                    tag = true;
                }
                continue;
            }
            if (in.ops[0].size == 64 && d == 0x20 && in.ops[0].mem.index == ZYDIS_REGISTER_NONE &&
                in.ops[1].type == ZYDIS_OPERAND_TYPE_REGISTER &&
                lgc_same_reg(in.ops[0].mem.base, table) && lgc_same_reg(in.ops[1].reg.value, dst))
                return true;
        }
    }
    return false;
}

} // namespace

void resolve_luau_gc_objects() {
    uint32_t lua_b = lgc_find_lua_b();
    if (!lua_b)
        return;
    uint32_t fullgc = lgc_find_fullgc(lua_b);
    std::vector<uint32_t> cands = gc_candidates(lua_b, fullgc);

    // 1. Mark / traverse function.
    MarkInfo mark;
    uint32_t markFn = 0;
    for (uint32_t fn : cands) {
        MarkInfo m = analyze_mark(lgc_disasm(fn));
        if (!m.has_tt || !m.has_marked)
            continue;
        if (!m.has_node && !m.has_lsz && !m.has_switch)
            continue;
        if (!markFn || m.score > mark.score || (m.score == mark.score && fn < markFn)) {
            mark = m;
            markFn = fn;
        }
    }
    if (markFn) {
        add_offset("LuauObject", "tt", mark.tt);
        add_offset("LuauObject", "marked", mark.marked);
        // CommonHeader in the Luau GC object layout is tt(+0), memcat(+1),
        // marked(+2); emit memcat when both neighbours were confirmed.
        if (mark.tt == 0 && mark.marked == 2)
            add_offset("LuauObject", "memcat", 1);
        if (mark.has_node)
            add_offset("LuauObject", "table_node", mark.table_node);
        if (mark.has_gclist)
            add_offset("LuauObject", "table_gclist", mark.table_gclist);
        if (mark.has_lsz)
            add_offset("LuauObject", "table_lsz", mark.table_lsz);
        if (mark.has_sizearray)
            add_offset("LuauObject", "table_sizearray", mark.table_sizearray);
    }

    // 2. Atomic / gray-list walk function.
    AtomicInfo atom;
    uint32_t atomFn = 0;
    for (uint32_t fn : cands) {
        AtomicInfo a = analyze_atomic(lgc_disasm(fn));
        if (!a.has_keytt || !a.has_array || !a.has_key)
            continue;
        if (!atomFn || a.score > atom.score || (a.score == atom.score && fn < atomFn)) {
            atom = a;
            atomFn = fn;
        }
    }
    if (atomFn) {
        if (atom.has_node && !mark.has_node)
            add_offset("LuauObject", "table_node", atom.table_node);
        if (atom.has_array)
            add_offset("LuauObject", "table_array", atom.table_array);
        if (atom.has_tvtt)
            add_offset("LuauObject", "tv_tt", atom.tv_tt);
        if (atom.has_keytt)
            add_offset("LuauObject", "node_keytt", atom.node_keytt);
        if (atom.has_key)
            add_offset("LuauObject", "node_key", atom.node_key);
        if (atom.has_nodesize)
            add_offset("LuauObject", "node_size", atom.node_size);
        if (atom.lsz.has_lsz)
            add_offset("LuauObject", "table_lsz", atom.lsz.lsz);
        if (atom.lsz.has_sizearray)
            add_offset("LuauObject", "table_sizearray", atom.lsz.sizearray);
    }

    // 3. String layout from the string intern helper.
    std::vector<uint32_t> direct = lgc_callees(lua_b);
    uint32_t bestLen = 0, bestData = 0, bestStrFn = 0;
    int bestHits = 0;
    for (uint32_t fn : cands) {
        uint32_t len = 0, data = 0;
        int hits = scan_string_fields(lgc_disasm(fn), len, data);
        if (hits <= 0)
            continue;
        bool isDirect = std::find(direct.begin(), direct.end(), fn) != direct.end();
        bool bestDirect = std::find(direct.begin(), direct.end(), bestStrFn) != direct.end();
        if (!bestStrFn || hits > bestHits || (hits == bestHits && isDirect && !bestDirect)) {
            bestStrFn = fn;
            bestHits = hits;
            bestLen = len;
            bestData = data;
        }
    }
    if (bestStrFn) {
        add_offset("LuauObject", "string_len", bestLen);
        add_offset("LuauObject", "string_data", bestData);
    }

    // 4. Dummy node: most referenced zero 32 byte block that table creation
    //    code stores into [table+0x20] after writing tag 6.
    std::vector<std::pair<size_t, uint32_t>> zeroCands;
    for (const auto& kv : g_lea) {
        if (kv.second.size() < 2)
            continue;
        if (!zero_data32(kv.first))
            continue;
        zeroCands.push_back({ kv.second.size(), kv.first });
    }
    std::sort(zeroCands.begin(), zeroCands.end(), [](const std::pair<size_t, uint32_t>& a, const std::pair<size_t, uint32_t>& b) {
        if (a.first != b.first)
            return a.first > b.first;
        return a.second < b.second;
    });
    uint32_t dummy = 0;
    for (const auto& zc : zeroCands) {
        auto it = g_lea.find(zc.second);
        if (it == g_lea.end())
            continue;
        if (dummy_evidence(zc.second, it->second)) {
            dummy = zc.second;
            break;
        }
    }
    if (dummy)
        add_offset("LuauGlobal", "dummynode", dummy);
}
