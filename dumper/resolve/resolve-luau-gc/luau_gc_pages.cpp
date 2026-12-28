#include "resolve/resolve-luau-gc/luau_gc_pages.h"
#include "resolve/resolve-luau-gc/luau_gc_util.h"
#include "core/add-offset/add_offset.h"
#include <algorithm>
#include <cstdint>
#include <vector>

namespace {

struct PageFields {
    uint32_t flag = 0;
    uint32_t data = 0;
    uint32_t block = 0;
    uint32_t size = 0;
    uint32_t next_all = 0;
    bool has_flag = false;
    bool has_data = false;
    bool has_block = false;
    bool has_size = false;
    bool has_next_all = false;
};

struct PageCandidate {
    uint32_t fn = 0;
    uint32_t stride = 0;
    uint32_t domain_base = 0;
    uint32_t count = 0;
    std::vector<uint32_t> roots;
    PageFields fields;
    int evidence = 0;
};

bool mem_base_disp(const ZydisDecodedOperand& op, ZydisRegister base, int64_t& disp) {
    if (op.type != ZYDIS_OPERAND_TYPE_MEMORY)
        return false;
    if (!lgc_same_reg(op.mem.base, base) || op.mem.index != ZYDIS_REGISTER_NONE)
        return false;
    if (!op.mem.disp.has_displacement)
        return false;
    disp = op.mem.disp.value;
    return true;
}

// Port of extract_page_fields from docs/find_luau_gc_offsets.py.
// The page iterator reads a page header: flag (cmp [page+flag], 1),
// data (lea reg, [page+data] and size - data), block (div), size (movsxd
// [page+size] - data) and the next-all-pages link (mov reg, [page+next] then
// mov page, reg). Every offset comes from the operands, nothing is hard-coded.
PageFields extract_page_fields(const std::vector<LgcInsn>& ins) {
    PageFields f;
    const size_t n = ins.size();
    for (size_t idx = 0; idx < n; idx++) {
        const LgcInsn& in = ins[idx];
        if (in.insn.mnemonic != ZYDIS_MNEMONIC_CMP || in.insn.operand_count_visible < 2)
            continue;
        const ZydisDecodedOperand& dst = in.ops[0];
        const ZydisDecodedOperand& src = in.ops[1];
        if (dst.type != ZYDIS_OPERAND_TYPE_MEMORY || dst.size != 32)
            continue;
        if (dst.mem.index != ZYDIS_REGISTER_NONE || !dst.mem.disp.has_displacement)
            continue;
        ZydisRegister page = lgc_reg_root(dst.mem.base);
        if (page == ZYDIS_REGISTER_NONE || page == ZYDIS_REGISTER_RSP || page == ZYDIS_REGISTER_RBP ||
            page == ZYDIS_REGISTER_RIP)
            continue;
        int64_t flag = 0;
        if (!lgc_op_imm(src, flag) || flag != 1)
            continue;
        if (dst.mem.disp.value <= 0 || dst.mem.disp.value >= 0x1000)
            continue;
        f.has_flag = true;
        f.flag = static_cast<uint32_t>(dst.mem.disp.value);

        // lea reg, [page+data] shortly before the flag compare.
        for (size_t step = 1; step <= 12 && step <= idx; step++) {
            const LgcInsn& l = ins[idx - step];
            if (l.insn.mnemonic != ZYDIS_MNEMONIC_LEA || l.insn.operand_count_visible < 2)
                continue;
            if (l.ops[0].type != ZYDIS_OPERAND_TYPE_REGISTER)
                continue;
            int64_t d = 0;
            if (mem_base_disp(l.ops[1], page, d) && d > 0 && d < 0x1000 && !f.has_data) {
                f.has_data = true;
                f.data = static_cast<uint32_t>(d);
                break;
            }
        }

        // movsxd reg, dword [page+disp] near the flag compare; the following
        // div gives page_block and the following sub gives page_size/page_data.
        const size_t lo = idx > 30 ? idx - 30 : 0;
        const size_t hi = std::min<size_t>(n, idx + 30);
        for (size_t j = lo; j < hi; j++) {
            const LgcInsn& m = ins[j];
            if (m.insn.mnemonic != ZYDIS_MNEMONIC_MOVSXD || m.insn.operand_count_visible < 2)
                continue;
            if (m.ops[0].type != ZYDIS_OPERAND_TYPE_REGISTER)
                continue;
            const ZydisDecodedOperand& mem = m.ops[1];
            if (mem.type != ZYDIS_OPERAND_TYPE_MEMORY || mem.size != 32)
                continue;
            if (mem.mem.index != ZYDIS_REGISTER_NONE || !mem.mem.disp.has_displacement)
                continue;
            if (!lgc_same_reg(mem.mem.base, page))
                continue;
            int64_t disp = mem.mem.disp.value;
            if (disp <= 0 || disp >= 0x1000)
                continue;
            ZydisRegister reg = m.ops[0].reg.value;
            const size_t kend = std::min<size_t>(n, j + 10);
            for (size_t k = j + 1; k < kend; k++) {
                const LgcInsn& x = ins[k];
                if (x.insn.mnemonic == ZYDIS_MNEMONIC_DIV && x.insn.operand_count_visible >= 1 &&
                    x.ops[0].type == ZYDIS_OPERAND_TYPE_REGISTER && lgc_same_reg(x.ops[0].reg.value, reg)) {
                    if (!f.has_block) {
                        f.has_block = true;
                        f.block = static_cast<uint32_t>(disp);
                    }
                }
                if (x.insn.mnemonic == ZYDIS_MNEMONIC_SUB && x.insn.operand_count_visible >= 2 &&
                    x.ops[0].type == ZYDIS_OPERAND_TYPE_REGISTER && lgc_same_reg(x.ops[0].reg.value, reg)) {
                    int64_t imm = 0;
                    if (lgc_op_imm(x.ops[1], imm) && imm >= 0 && imm < 0x1000) {
                        if (!f.has_size) {
                            f.has_size = true;
                            f.size = static_cast<uint32_t>(disp);
                        }
                        if (!f.has_data) {
                            f.has_data = true;
                            f.data = static_cast<uint32_t>(imm);
                        }
                    }
                }
            }
        }

        // mov reg, [page+disp] ... mov page, reg -> page_next_all.
        const size_t jlo = idx > 20 ? idx - 20 : 0;
        const size_t jhi = std::min<size_t>(n, idx + 60);
        for (size_t j = jlo; j < jhi && !f.has_next_all; j++) {
            const LgcInsn& m = ins[j];
            if (m.insn.mnemonic != ZYDIS_MNEMONIC_MOV || m.insn.operand_count_visible < 2)
                continue;
            if (m.ops[0].type != ZYDIS_OPERAND_TYPE_REGISTER)
                continue;
            int64_t disp = 0;
            if (!mem_base_disp(m.ops[1], page, disp) || disp <= 0 || disp >= 0x1000)
                continue;
            ZydisRegister link_reg = m.ops[0].reg.value;
            for (size_t k = j + 1; k < n; k++) {
                const LgcInsn& x = ins[k];
                if (x.insn.mnemonic != ZYDIS_MNEMONIC_MOV || x.insn.operand_count_visible < 2)
                    continue;
                if (x.ops[0].type != ZYDIS_OPERAND_TYPE_REGISTER || x.ops[1].type != ZYDIS_OPERAND_TYPE_REGISTER)
                    continue;
                if (lgc_same_reg(x.ops[0].reg.value, page) && lgc_same_reg(x.ops[1].reg.value, link_reg)) {
                    f.has_next_all = true;
                    f.next_all = static_cast<uint32_t>(disp);
                    break;
                }
            }
        }
        break;
    }
    return f;
}

// Port of the function body part of detect_page_functions.
bool parse_page_candidate(uint32_t fn, PageCandidate& out) {
    const std::vector<LgcInsn> ins = lgc_disasm(fn);
    const size_t n = ins.size();
    if (!n)
        return false;

    for (size_t idx = 0; idx < n; idx++) {
        const LgcInsn& in = ins[idx];
        if (in.insn.mnemonic != ZYDIS_MNEMONIC_SUB || in.insn.operand_count_visible < 2)
            continue;
        if (in.ops[0].type != ZYDIS_OPERAND_TYPE_REGISTER)
            continue;
        int64_t one = 0;
        if (!lgc_op_imm(in.ops[1], one) || one != 1)
            continue;
        ZydisRegister creg = in.ops[0].reg.value;

        bool has_jnz = false;
        for (size_t j = idx + 1; j < std::min<size_t>(n, idx + 4); j++) {
            if (ins[j].insn.mnemonic == ZYDIS_MNEMONIC_JNZ) {
                has_jnz = true;
                break;
            }
        }
        if (!has_jnz)
            continue;

        uint32_t stride = 0;
        ZydisRegister base_reg = ZYDIS_REGISTER_NONE;
        for (size_t step = 1; step <= 4 && step <= idx; step++) {
            const LgcInsn& a = ins[idx - step];
            if (a.insn.mnemonic != ZYDIS_MNEMONIC_ADD || a.insn.operand_count_visible < 2)
                continue;
            if (a.ops[0].type != ZYDIS_OPERAND_TYPE_REGISTER)
                continue;
            if (lgc_same_reg(a.ops[0].reg.value, creg))
                continue;
            if (lgc_reg_root(a.ops[0].reg.value) == ZYDIS_REGISTER_RSP)
                continue;
            int64_t v = 0;
            if (!lgc_op_imm(a.ops[1], v))
                continue;
            if (v >= 0x20 && v <= 0x4000) {
                stride = static_cast<uint32_t>(v);
                base_reg = a.ops[0].reg.value;
                break;
            }
        }
        if (!stride || base_reg == ZYDIS_REGISTER_NONE)
            continue;

        uint32_t domain_base = 0;
        uint32_t count = 0;
        const size_t dstart = idx > 30 ? idx - 30 : 0;
        for (size_t j = idx; j-- > dstart;) {
            const LgcInsn& a = ins[j];
            if (a.insn.mnemonic != ZYDIS_MNEMONIC_ADD || a.insn.operand_count_visible < 2)
                continue;
            if (a.ops[0].type != ZYDIS_OPERAND_TYPE_REGISTER || !lgc_same_reg(a.ops[0].reg.value, base_reg))
                continue;
            int64_t v = 0;
            if (!lgc_op_imm(a.ops[1], v))
                continue;
            if (v != static_cast<int64_t>(stride) && v > static_cast<int64_t>(stride) && v < 0x100000) {
                domain_base = static_cast<uint32_t>(v);
                const size_t kend = std::min<size_t>(n, std::min<size_t>(idx, j + 8));
                for (size_t k = j + 1; k < kend; k++) {
                    const LgcInsn& m = ins[k];
                    if (m.insn.mnemonic != ZYDIS_MNEMONIC_MOV || m.insn.operand_count_visible < 2)
                        continue;
                    if (m.ops[0].type != ZYDIS_OPERAND_TYPE_REGISTER)
                        continue;
                    int64_t cv = 0;
                    if (lgc_op_imm(m.ops[1], cv) && cv >= 2 && cv <= 32) {
                        count = static_cast<uint32_t>(cv);
                        break;
                    }
                }
                break;
            }
        }
        if (!domain_base || !count)
            continue;

        // List heads loaded from G (same base register as the domain/stride adds).
        std::vector<uint32_t> roots;
        for (size_t j = 0; j < idx; j++) {
            const LgcInsn& m = ins[j];
            if (m.insn.mnemonic != ZYDIS_MNEMONIC_MOV || m.insn.operand_count_visible < 2)
                continue;
            if (m.ops[0].type != ZYDIS_OPERAND_TYPE_REGISTER)
                continue;
            const ZydisDecodedOperand& mem = m.ops[1];
            if (mem.type != ZYDIS_OPERAND_TYPE_MEMORY)
                continue;
            if (!lgc_same_reg(mem.mem.base, base_reg) || mem.mem.index != ZYDIS_REGISTER_NONE)
                continue;
            if (!mem.mem.disp.has_displacement)
                continue;
            int64_t d = mem.mem.disp.value;
            // Small displacements are not the list heads (0x20 is the L->G anchor).
            if (d < 0x10 || d == 0x20 || d >= 0x2000)
                continue;
            uint32_t dv = static_cast<uint32_t>(d);
            if (std::find(roots.begin(), roots.end(), dv) == roots.end())
                roots.push_back(dv);
        }
        if (roots.empty())
            continue;

        out.fn = fn;
        out.stride = stride;
        out.domain_base = domain_base;
        out.count = count;
        out.roots = roots;
        out.fields = extract_page_fields(ins);
        out.evidence = 0;
        for (const LgcInsn& m : ins) {
            for (uint8_t o = 0; o < m.insn.operand_count_visible && o < ZYDIS_MAX_OPERAND_COUNT; o++) {
                const ZydisDecodedOperand& op = m.ops[o];
                if (op.type != ZYDIS_OPERAND_TYPE_MEMORY || op.mem.index != ZYDIS_REGISTER_NONE)
                    continue;
                if (!op.mem.disp.has_displacement)
                    continue;
                int64_t d = op.mem.disp.value;
                if (d == 0x20 || d == 0x24 || d == 0x30 || d == 0x34 || d == 0x38 || d == 0x40)
                    out.evidence++;
            }
        }
        return true;
    }
    return false;
}

// Raw scan part of detect_page_functions: sub reg, 1; jnz shortly after, with
// an imm32 add (0x81) in the 16 bytes before (the domain list stride loop).
std::vector<uint32_t> scan_page_functions() {
    std::vector<uint32_t> funcs;
    uint32_t tr = 0, ts = 0;
    if (!lgc_text(tr, ts) || !ts)
        return funcs;
    const uint32_t tend = tr + ts;
    for (uint32_t i = tr; i + 4 <= tend; i++) {
        uint8_t b0 = lgc_u8(i);
        if ((b0 != 0x48 && b0 != 0x49) || lgc_u8(i + 1) != 0x83)
            continue;
        uint8_t b2 = lgc_u8(i + 2);
        if (b2 < 0xE8 || b2 > 0xEF || lgc_u8(i + 3) != 0x01)
            continue;
        bool has_add = false;
        const uint32_t wlo = i >= tr + 16 ? i - 16 : tr;
        for (uint32_t k = wlo; k < i; k++) {
            if (lgc_u8(k) == 0x81) {
                has_add = true;
                break;
            }
        }
        if (!has_add)
            continue;
        bool has_jump = false;
        const uint32_t ahi = std::min<uint32_t>(tend, i + 12);
        for (uint32_t k = i + 4; k < ahi; k++) {
            if (lgc_u8(k) == 0x75) {
                has_jump = true;
                break;
            }
            if (lgc_u8(k) == 0x0F && k + 1 < ahi && lgc_u8(k + 1) == 0x85) {
                has_jump = true;
                break;
            }
        }
        if (!has_jump)
            continue;
        uint32_t fn = lgc_func_start(i);
        if (fn && std::find(funcs.begin(), funcs.end(), fn) == funcs.end())
            funcs.push_back(fn);
    }
    return funcs;
}

// Port of find_free_list_helpers: look in the full-GC call graph for small
// helpers that store to both +0x10 and +0x18 (page free-list insert/remove
// cross-links). Returns true when that shape exists.
bool has_free_list_helper() {
    uint32_t fullgc = lgc_find_fullgc();
    if (!fullgc)
        return false;
    struct Node {
        uint32_t fn;
        int depth;
    };
    std::vector<uint32_t> seen;
    std::vector<Node> queue;
    seen.push_back(fullgc);
    queue.push_back({ fullgc, 0 });
    for (size_t qi = 0; qi < queue.size(); qi++) {
        const uint32_t fn = queue[qi].fn;
        const int depth = queue[qi].depth;
        if (depth >= 2) {
            uint32_t end = lgc_func_end(fn);
            uint32_t size = end > fn ? end - fn : 0;
            if (size > 0 && size <= 0x600) {
                bool has10 = false, has18 = false;
                for (const LgcInsn& in : lgc_disasm(fn)) {
                    if (in.insn.mnemonic != ZYDIS_MNEMONIC_MOV || in.insn.operand_count_visible < 2)
                        continue;
                    const ZydisDecodedOperand& dst = in.ops[0];
                    const ZydisDecodedOperand& src = in.ops[1];
                    if (dst.type != ZYDIS_OPERAND_TYPE_MEMORY || dst.size != 64)
                        continue;
                    if (dst.mem.index != ZYDIS_REGISTER_NONE || !dst.mem.disp.has_displacement)
                        continue;
                    if (src.type != ZYDIS_OPERAND_TYPE_REGISTER && src.type != ZYDIS_OPERAND_TYPE_IMMEDIATE)
                        continue;
                    ZydisRegister base = lgc_reg_root(dst.mem.base);
                    if (base == ZYDIS_REGISTER_NONE || base == ZYDIS_REGISTER_RSP || base == ZYDIS_REGISTER_RBP ||
                        base == ZYDIS_REGISTER_RIP)
                        continue;
                    int64_t d = dst.mem.disp.value;
                    if (d == 0x10)
                        has10 = true;
                    else if (d == 0x18)
                        has18 = true;
                }
                if (has10 && has18)
                    return true;
            }
        }
        if (depth >= 3)
            continue;
        for (uint32_t c : lgc_callees(fn)) {
            uint32_t cs = lgc_func_start(c);
            if (!cs)
                cs = c;
            if (cs == fn)
                continue;
            if (std::find(seen.begin(), seen.end(), cs) == seen.end()) {
                seen.push_back(cs);
                queue.push_back({ cs, depth + 1 });
            }
        }
    }
    return false;
}

} // namespace

void resolve_luau_gc_pages() {
    std::vector<PageCandidate> cands;
    for (uint32_t fn : scan_page_functions()) {
        PageCandidate c;
        if (parse_page_candidate(fn, c))
            cands.push_back(c);
    }
    if (!cands.empty()) {
        std::sort(cands.begin(), cands.end(), [](const PageCandidate& a, const PageCandidate& b) {
            if (a.roots.size() != b.roots.size())
                return a.roots.size() > b.roots.size();
            if (a.evidence != b.evidence)
                return a.evidence > b.evidence;
            return a.fn < b.fn;
        });
        const PageCandidate& c = cands.front();
        add_offset("LuauGlobal", "gcopages", c.roots[0]);
        if (c.roots.size() >= 2)
            add_offset("LuauGlobal", "gcopages_large", c.roots[1]);
        add_offset("LuauGlobal", "gcopages_domains", c.domain_base);
        add_offset("LuauGlobal", "gcopages_domain_stride", c.stride);
        add_offset("LuauGlobal", "gcopages_domain_count", c.count);
        if (c.fields.has_next_all) {
            add_offset("LuauGlobal", "page_next_all", c.fields.next_all);
            add_offset("LuauObject", "page_next", c.fields.next_all);
        }
        if (c.fields.has_size)
            add_offset("LuauObject", "page_size", c.fields.size);
        if (c.fields.has_block)
            add_offset("LuauObject", "page_block", c.fields.block);
        if (c.fields.has_data)
            add_offset("LuauObject", "page_data", c.fields.data);
    }
    if (has_free_list_helper())
        add_offset("LuauGlobal", "page_next_free", 0x18);
}
