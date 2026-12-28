#include "resolve/resolve-luau-gc/luau_gc_script_context.h"
#include "resolve/resolve-luau-gc/luau_gc_util.h"
#include "core/add-offset/add_offset.h"
#include "process/attach/attach.h"
#include "rtti/find-vtable/find_vtable.h"
#include "rtti/scan-vtables/scan_vtables.h"
#include <algorithm>
#include <cstdint>
#include <map>
#include <queue>
#include <set>
#include <string>
#include <utility>
#include <vector>

// Disassemble the whole function (merged .pdata range, page-crossing safe).
static std::vector<LgcInsn> disasm_full(uint32_t fn) {
    return lgc_disasm(fn);
}

// ScriptContext RTTI -> vtables. Every vtable entry is a function pointer (VA in
// the cached image), so the whole method set can be collected without IDA.
static bool script_context_vtables(std::vector<uint32_t>& out) {
    std::vector<uint32_t> vt = find_vtable(".?AVScriptContext@RBX@@");
    if (vt.empty()) {
        for (const auto& kv : g_vtables) {
            if (kv.first.find("ScriptContext@RBX") == std::string::npos)
                continue;
            vt.insert(vt.end(), kv.second.begin(), kv.second.end());
        }
    }
    std::sort(vt.begin(), vt.end());
    vt.erase(std::unique(vt.begin(), vt.end()), vt.end());
    out = vt;
    return !out.empty();
}

static std::set<uint32_t> script_context_methods(const std::vector<uint32_t>& vtables) {
    std::set<uint32_t> methods;
    for (uint32_t vt : vtables) {
        int nontext_run = 0;
        for (uint32_t k = 0; k < 4096; k++) {
            uint64_t v = lgc_u64(vt + k * 8);
            if (v < g_base)
                break;
            uint64_t fr64 = v - g_base;
            if (fr64 >= g_size)
                break;
            uint32_t fr = (uint32_t)fr64;
            if (!lgc_in_text(fr)) {
                // A COL pointer can sit between sub-vtable method lists; skip a
                // single non-code slot, stop when the vtable group ended.
                if (++nontext_run >= 2)
                    break;
                continue;
            }
            nontext_run = 0;
            methods.insert(fr);
        }
    }
    return methods;
}

// Walk code callers upward from lua_newstate until a ScriptContext vtable
// method is reached. The returned chain is [method, ..., builder].
static bool find_state_chain(uint32_t newstate_fn, const std::set<uint32_t>& methods, std::vector<uint32_t>& chain_out) {
    if (!newstate_fn)
        return false;
    std::vector<uint32_t> direct = lgc_callers(newstate_fn);
    std::sort(direct.begin(), direct.end());
    for (uint32_t d : direct) {
        std::queue<std::pair<uint32_t, std::vector<uint32_t>>> q;
        std::set<uint32_t> seen;
        q.push({ d, { d } });
        seen.insert(d);
        while (!q.empty()) {
            auto cur = q.front();
            q.pop();
            uint32_t fn = cur.first;
            if (methods.count(fn) && cur.second.size() >= 3) {
                chain_out.assign(cur.second.rbegin(), cur.second.rend());
                return true;
            }
            if (cur.second.size() >= 5 || seen.size() > 50000)
                continue;
            std::vector<uint32_t> parents = lgc_callers(fn);
            std::sort(parents.begin(), parents.end());
            for (uint32_t p : parents) {
                if (p == fn || seen.count(p))
                    continue;
                seen.insert(p);
                std::vector<uint32_t> next = cur.second;
                next.push_back(p);
                q.push({ p, next });
            }
        }
    }
    return false;
}

// The builder stores the encoded lua_State* low/high dwords at the same field
// displacement: lea dest,[entry+off]; ...; mov [entry+off],dest;
// lea dest,[entry+off]; ...; mov [entry+off+4],dest.
static bool find_encoded_field(uint32_t builder, uint32_t& field_off) {
    std::vector<LgcInsn> ins = disasm_full(builder);
    for (size_t i = 0; i < ins.size(); i++) {
        const LgcInsn& in = ins[i];
        if (in.insn.mnemonic != ZYDIS_MNEMONIC_LEA || in.insn.operand_count_visible < 2)
            continue;
        if (in.ops[0].type != ZYDIS_OPERAND_TYPE_REGISTER || in.ops[1].type != ZYDIS_OPERAND_TYPE_MEMORY)
            continue;
        const ZydisDecodedOperand& mem = in.ops[1];
        if (mem.mem.index != ZYDIS_REGISTER_NONE)
            continue;
        ZydisRegister base = lgc_reg_root(mem.mem.base);
        if (base == ZYDIS_REGISTER_NONE || base == ZYDIS_REGISTER_RSP || base == ZYDIS_REGISTER_RBP ||
            base == ZYDIS_REGISTER_RIP)
            continue;
        if (!mem.mem.disp.has_displacement)
            continue;
        int64_t off = mem.mem.disp.value;
        if (off <= 0 || off >= 0x10000)
            continue;
        ZydisRegister dest = in.ops[0].reg.value;
        bool low = false, high = false;
        for (size_t j = i + 1; j < ins.size() && j <= i + 4; j++) {
            const LgcInsn& m = ins[j];
            if (m.insn.mnemonic != ZYDIS_MNEMONIC_MOV || m.insn.operand_count_visible < 2)
                continue;
            if (m.ops[0].type != ZYDIS_OPERAND_TYPE_MEMORY || m.ops[0].size != 32)
                continue;
            if (!lgc_same_reg(m.ops[0].mem.base, base) || m.ops[0].mem.index != ZYDIS_REGISTER_NONE)
                continue;
            int64_t d = m.ops[0].mem.disp.has_displacement ? m.ops[0].mem.disp.value : 0;
            if (d == off && lgc_op_reg(m.ops[1], dest)) {
                low = true;
                break;
            }
        }
        for (size_t j = i + 1; j < ins.size() && j <= i + 8; j++) {
            const LgcInsn& m = ins[j];
            if (m.insn.mnemonic != ZYDIS_MNEMONIC_MOV || m.insn.operand_count_visible < 2)
                continue;
            if (m.ops[0].type != ZYDIS_OPERAND_TYPE_MEMORY || m.ops[0].size != 32)
                continue;
            if (!lgc_same_reg(m.ops[0].mem.base, base) || m.ops[0].mem.index != ZYDIS_REGISTER_NONE)
                continue;
            int64_t d = m.ops[0].mem.disp.has_displacement ? m.ops[0].mem.disp.value : 0;
            if (d == off + 4 && lgc_op_reg(m.ops[1], dest)) {
                high = true;
                break;
            }
        }
        if (low && high) {
            field_off = (uint32_t)off;
            return true;
        }
    }
    return false;
}

// init_fn calls mid_fn with ScriptContext + arg_off; mid_fn clears the
// two-entry array at ScriptContext + arg_off + add_off and has size total.
static bool find_entry_setup(const std::vector<uint32_t>& chain, uint32_t& arg_off, uint32_t& add_off, uint32_t& total) {
    if (chain.size() < 3)
        return false;
    uint32_t init_fn = chain[0];
    uint32_t mid_fn = chain[1];

    std::map<ZydisRegister, int64_t> regs;
    regs[ZYDIS_REGISTER_RCX] = 0; // 'this' starts in rcx
    bool got_arg = false;
    for (const LgcInsn& in : disasm_full(init_fn)) {
        if (in.insn.mnemonic == ZYDIS_MNEMONIC_LEA && in.insn.operand_count_visible >= 2 &&
            in.ops[0].type == ZYDIS_OPERAND_TYPE_REGISTER && in.ops[1].type == ZYDIS_OPERAND_TYPE_MEMORY) {
            const ZydisDecodedOperand& mem = in.ops[1];
            if (mem.mem.index == ZYDIS_REGISTER_NONE) {
                ZydisRegister base = lgc_reg_root(mem.mem.base);
                auto it = regs.find(base);
                if (it != regs.end()) {
                    int64_t d = mem.mem.disp.has_displacement ? mem.mem.disp.value : 0;
                    if (d >= 0 && d < 0x100000)
                        regs[lgc_reg_root(in.ops[0].reg.value)] = it->second + d;
                }
            }
        } else if (in.insn.mnemonic == ZYDIS_MNEMONIC_MOV && in.insn.operand_count_visible >= 2 &&
                   in.ops[0].type == ZYDIS_OPERAND_TYPE_REGISTER && in.ops[1].type == ZYDIS_OPERAND_TYPE_REGISTER) {
            ZydisRegister src = lgc_reg_root(in.ops[1].reg.value);
            auto it = regs.find(src);
            if (it != regs.end() && src != ZYDIS_REGISTER_RSP && src != ZYDIS_REGISTER_RBP)
                regs[lgc_reg_root(in.ops[0].reg.value)] = it->second;
        }
        if (in.insn.mnemonic == ZYDIS_MNEMONIC_CALL && in.insn.length == 5 && lgc_u8(in.rva) == 0xE8) {
            int32_t rel = (int32_t)lgc_u32(in.rva + 1);
            uint32_t target = (uint32_t)((int64_t)in.rva + 5 + rel);
            if (target == mid_fn) {
                auto it = regs.find(ZYDIS_REGISTER_RCX);
                if (it != regs.end()) {
                    if (it->second < 0 || it->second >= 0x10000)
                        return false;
                    arg_off = (uint32_t)it->second;
                    got_arg = true;
                    break;
                }
            }
        }
    }
    if (!got_arg)
        return false;

    std::vector<LgcInsn> mid = disasm_full(mid_fn);
    for (size_t i = 0; i < mid.size(); i++) {
        const LgcInsn& in = mid[i];
        if (in.insn.mnemonic != ZYDIS_MNEMONIC_LEA || in.insn.operand_count_visible < 2)
            continue;
        if (in.ops[0].type != ZYDIS_OPERAND_TYPE_REGISTER || in.ops[1].type != ZYDIS_OPERAND_TYPE_MEMORY)
            continue;
        const ZydisDecodedOperand& mem = in.ops[1];
        if (mem.mem.index != ZYDIS_REGISTER_NONE)
            continue;
        ZydisRegister base = lgc_reg_root(mem.mem.base);
        if (base == ZYDIS_REGISTER_NONE || base == ZYDIS_REGISTER_RSP || base == ZYDIS_REGISTER_RBP ||
            base == ZYDIS_REGISTER_RIP)
            continue;
        if (!mem.mem.disp.has_displacement)
            continue;
        int64_t val = mem.mem.disp.value;
        if (val < 0x40 || val > 0x1000)
            continue;
        for (size_t j = i + 1; j < mid.size() && j <= i + 4; j++) {
            const LgcInsn& m = mid[j];
            if (m.insn.mnemonic != ZYDIS_MNEMONIC_MOV || m.insn.operand_count_visible < 2)
                continue;
            if (!lgc_op_reg(m.ops[0], ZYDIS_REGISTER_R8) || m.ops[1].type != ZYDIS_OPERAND_TYPE_IMMEDIATE)
                continue;
            int64_t v = m.ops[1].imm.is_signed ? m.ops[1].imm.value.s : (int64_t)m.ops[1].imm.value.u;
            if (v < 0x100 || v > 0x4000)
                continue;
            add_off = (uint32_t)val;
            total = (uint32_t)v;
            return true;
        }
    }
    return false;
}

void resolve_luau_gc_script_context() {
    std::vector<uint32_t> vtables;
    if (!script_context_vtables(vtables))
        return;
    std::set<uint32_t> methods = script_context_methods(vtables);
    if (methods.empty())
        return;

    LgcNewstate ns = lgc_find_newstate();
    if (!ns.fn)
        return;

    std::vector<uint32_t> chain;
    if (!find_state_chain(ns.fn, methods, chain))
        return;
    if (chain.size() < 3)
        return;

    uint32_t field_off = 0;
    if (!find_encoded_field(chain.back(), field_off))
        return;

    uint32_t arg_off = 0, add_off = 0, total = 0;
    if (!find_entry_setup(chain, arg_off, add_off, total))
        return;

    uint64_t entry_base = (uint64_t)arg_off + add_off;
    if (entry_base == 0 || entry_base % 8 != 0)
        return;
    if (field_off % 4 != 0 || field_off + 4 > entry_base)
        return;
    if (total == 0 || total != entry_base * 2)
        return;
    uint64_t main_slot = entry_base + field_off;
    uint64_t core_slot = entry_base * 2 + field_off;
    if (main_slot > 0x10000 || core_slot > 0x10000)
        return;

    add_offset("ScriptContext", "LuaState", main_slot);
    add_offset("ScriptContext", "LuaState2", main_slot);
    add_offset("ScriptContext", "LuaStateMain", main_slot);
    add_offset("ScriptContext", "LuaStateAlt", core_slot);
    add_offset("ScriptContext", "LuaStateCore", core_slot);
}
