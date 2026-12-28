#include "reflect/decode-accessor/decode_accessor.h"
#include "code/decode-insn/decode_insn.h"
#include "process/read-qword/read_qword.h"
#include "reflect/derive-accessor-layout/derive_accessor_layout.h"
#include "rtti/rtti-of/rtti_of.h"
#include <algorithm>
#include <map>
#include <utility>
#include <vector>

Decoded decode_accessor(uint64_t acc) {
    auto run = [acc]() {
        Decoded r{};
        uint64_t getter = read_qword(acc + g_acc_get);
        ZydisDecodedInstruction insn;
        ZydisDecodedOperand ops[ZYDIS_MAX_OPERAND_COUNT];
        // offset of this relative to the instance, tracked through the stub, the setter stub adjusts it the same way
        std::map<ZydisRegister, int64_t> at;
        bool reached = false;
        uint64_t ea = 0;
        for (uint32_t slot : { g_slot_get, g_slot_set }) {
            at = { { ZYDIS_REGISTER_RDX, 0 }, { ZYDIS_REGISTER_R8, 0 } };
            reached = false;
            ea = read_qword(read_qword(acc) + slot * 8);
            for (int i = 0; i < 40 && decode_insn(ea, insn, ops); i++) {
                bool dst = ops[0].type == ZYDIS_OPERAND_TYPE_REGISTER && (ops[0].actions & ZYDIS_OPERAND_ACTION_MASK_WRITE);
                if (insn.mnemonic == ZYDIS_MNEMONIC_CALL || insn.mnemonic == ZYDIS_MNEMONIC_JMP) {
                    reached = true;
                    break;
                }
                if (insn.meta.category == ZYDIS_CATEGORY_CMOV) {
                } else if (insn.mnemonic == ZYDIS_MNEMONIC_LEA && dst && ops[1].type == ZYDIS_OPERAND_TYPE_MEMORY && ops[1].mem.index == ZYDIS_REGISTER_NONE && at.count(ops[1].mem.base)) {
                    at[ops[0].reg.value] = at[ops[1].mem.base] + ops[1].mem.disp.value;
                } else if (insn.mnemonic == ZYDIS_MNEMONIC_MOV && dst && ops[1].type == ZYDIS_OPERAND_TYPE_REGISTER && at.count(ops[1].reg.value)) {
                    at[ops[0].reg.value] = at[ops[1].reg.value];
                } else if ((insn.mnemonic == ZYDIS_MNEMONIC_ADD || insn.mnemonic == ZYDIS_MNEMONIC_SUB) && dst && ops[1].type == ZYDIS_OPERAND_TYPE_IMMEDIATE && at.count(ops[0].reg.value)) {
                    at[ops[0].reg.value] += insn.mnemonic == ZYDIS_MNEMONIC_ADD ? (int64_t)ops[1].imm.value.s : -(int64_t)ops[1].imm.value.s;
                } else if (dst) {
                    at.erase(ops[0].reg.value);
                }
                if (insn.mnemonic == ZYDIS_MNEMONIC_RET)
                    break;
                ea += insn.length;
            }
            if (reached && at.count(ZYDIS_REGISTER_RCX))
                break;
        }
        // without the stub the adjust comes from the rtti base class offset later
        r.known = reached && at.count(ZYDIS_REGISTER_RCX);
        int64_t adj = r.known ? at[ZYDIS_REGISTER_RCX] : 0;
        r.adj = adj;
        // alias: registers holding this plus a delta, derived: registers holding a pointer read from this
        // as {offset of that pointer, delta inside the pointed object}
        std::map<ZydisRegister, int64_t> alias = { { ZYDIS_REGISTER_RCX, 0 } };
        std::map<ZydisRegister, std::pair<int64_t, int64_t>> derived;
        std::vector<int64_t> disps, deep, saved;
        int64_t first = 0, strlea = -1, weak = -1;
        int shift = 0;
        bool flagload = false;
        // a string getter hands a pointer to the field to the copy routine
        const std::string* an = rtti_of(acc);
        bool str = an && an->find("basic_string") != std::string::npos;
        // a content getter reads the kind at the start of the content, or hands the whole content to the copy routine
        bool content = an && (an->find("?AVContent@") != std::string::npos || an->find("?AVContentId@") != std::string::npos);
        // an instance getter returns a raw pointer, the instance itself is held as a weak_ptr
        bool ptr = an && (an->find("@@EBAPEAV") != std::string::npos || an->find("@@EAAPEAV") != std::string::npos);
        ea = getter;
        for (int i = 0; i < 64 && decode_insn(ea, insn, ops); i++) {
            for (int k = 0; k < insn.operand_count_visible; k++) {
                if (ops[k].type != ZYDIS_OPERAND_TYPE_MEMORY || ops[k].mem.index != ZYDIS_REGISTER_NONE)
                    continue;
                ZydisRegister b = ops[k].mem.base;
                if (alias.count(b)) {
                    disps.push_back(alias[b] + ops[k].mem.disp.value);
                    if (b == ZYDIS_REGISTER_RBX || b == ZYDIS_REGISTER_RBP || b == ZYDIS_REGISTER_RSI || b == ZYDIS_REGISTER_RDI || (b >= ZYDIS_REGISTER_R12 && b <= ZYDIS_REGISTER_R15))
                        saved.push_back(alias[b] + ops[k].mem.disp.value);
                } else if (derived.count(b) && insn.mnemonic != ZYDIS_MNEMONIC_LEA) {
                    if (!r.chain)
                        first = derived[b].first;
                    r.chain = true;
                    r.ind = true;
                    deep.push_back(derived[b].second + ops[k].mem.disp.value);
                }
            }
            // a plain getter has no real branches, anything else is computing the value
            if (insn.meta.category == ZYDIS_CATEGORY_COND_BR)
                r.ind = true;
            // weak_ptr lock: a locked increment of the use count in the control block that sits right after the object pointer
            if (ptr && (insn.attributes & ZYDIS_ATTRIB_HAS_LOCK) && ops[0].type == ZYDIS_OPERAND_TYPE_MEMORY && ops[0].mem.disp.value == 8 && derived.count(ops[0].mem.base) && derived[ops[0].mem.base].second == 0 && weak < 0)
                weak = derived[ops[0].mem.base].first - (int64_t)sizeof(void*);
            // a flag getter loads one byte through the pointer, shifts the bit down and masks it
            if (insn.mnemonic == ZYDIS_MNEMONIC_MOVZX && ops[1].type == ZYDIS_OPERAND_TYPE_MEMORY && ops[1].size == 8 && derived.count(ops[1].mem.base))
                flagload = true;
            else if (flagload && insn.mnemonic == ZYDIS_MNEMONIC_SHR && ops[1].type == ZYDIS_OPERAND_TYPE_IMMEDIATE)
                shift = (int)ops[1].imm.value.u;
            else if (flagload && insn.mnemonic == ZYDIS_MNEMONIC_AND && ops[1].type == ZYDIS_OPERAND_TYPE_IMMEDIATE) {
                r.mask = (uint32_t)(ops[1].imm.value.u << shift);
                flagload = false;
            } else if (flagload && insn.mnemonic == ZYDIS_MNEMONIC_TEST && ops[1].type == ZYDIS_OPERAND_TYPE_IMMEDIATE) {
                r.mask = (uint32_t)ops[1].imm.value.u;
                flagload = false;
            }
            if (insn.mnemonic == ZYDIS_MNEMONIC_CALL) {
                // a call clobbers the volatile registers, the saved ones keep their meaning
                r.ind = true;
                for (ZydisRegister v : { ZYDIS_REGISTER_RAX, ZYDIS_REGISTER_RCX, ZYDIS_REGISTER_RDX, ZYDIS_REGISTER_R8, ZYDIS_REGISTER_R9, ZYDIS_REGISTER_R10, ZYDIS_REGISTER_R11 }) {
                    alias.erase(v);
                    derived.erase(v);
                }
            } else if (insn.meta.category == ZYDIS_CATEGORY_CMOV) {
            } else if (ops[0].type == ZYDIS_OPERAND_TYPE_REGISTER && (ops[0].actions & ZYDIS_OPERAND_ACTION_MASK_WRITE)) {
                ZydisRegister d = ops[0].reg.value;
                bool has_a = false, has_d = false;
                int64_t va = 0;
                std::pair<int64_t, int64_t> vd;
                if (insn.mnemonic == ZYDIS_MNEMONIC_LEA && ops[1].type == ZYDIS_OPERAND_TYPE_MEMORY && ops[1].mem.index == ZYDIS_REGISTER_NONE && alias.count(ops[1].mem.base)) {
                    has_a = true;
                    va = alias[ops[1].mem.base] + ops[1].mem.disp.value;
                    if ((str || content) && strlea < 0 && va > 0)
                        strlea = va;
                } else if (insn.mnemonic == ZYDIS_MNEMONIC_LEA && ops[1].type == ZYDIS_OPERAND_TYPE_MEMORY && ops[1].mem.index == ZYDIS_REGISTER_NONE && derived.count(ops[1].mem.base)) {
                    has_d = true;
                    vd = { derived[ops[1].mem.base].first, derived[ops[1].mem.base].second + ops[1].mem.disp.value };
                } else if (insn.mnemonic == ZYDIS_MNEMONIC_MOV && ops[1].type == ZYDIS_OPERAND_TYPE_REGISTER && alias.count(ops[1].reg.value)) {
                    has_a = true;
                    va = alias[ops[1].reg.value];
                } else if (insn.mnemonic == ZYDIS_MNEMONIC_MOV && ops[1].type == ZYDIS_OPERAND_TYPE_REGISTER && derived.count(ops[1].reg.value)) {
                    has_d = true;
                    vd = derived[ops[1].reg.value];
                } else if (insn.mnemonic == ZYDIS_MNEMONIC_MOV && ops[0].size == 64 && ops[1].type == ZYDIS_OPERAND_TYPE_MEMORY && ops[1].mem.index == ZYDIS_REGISTER_NONE && alias.count(ops[1].mem.base)) {
                    has_d = true;
                    vd = { alias[ops[1].mem.base] + ops[1].mem.disp.value, 0 };
                }
                alias.erase(d);
                derived.erase(d);
                if (has_a)
                    alias[d] = va;
                if (has_d)
                    derived[d] = vd;
            }
            if (insn.mnemonic == ZYDIS_MNEMONIC_RET)
                break;
            // the url copy sits behind a short jump over the other content kinds
            if (insn.mnemonic == ZYDIS_MNEMONIC_JMP && !(content && ops[0].type == ZYDIS_OPERAND_TYPE_IMMEDIATE && ops[0].imm.value.s > 0 && ops[0].imm.value.s < 0x100))
                break;
            ea += insn.length;
        }
        int64_t m = INT64_MAX, neg = INT64_MIN;
        for (int64_t d : disps) {
            if (d >= 0 && d < m)
                m = d;
            if (d < 0 && d > neg)
                neg = d;
        }
        // a field of an earlier base class sits below this
        if (m == INT64_MAX && neg != INT64_MIN && !r.ind && (!r.known || adj + neg >= 0))
            m = neg;
        if (m != INT64_MAX) {
            r.ok = true;
            r.off = adj + m;
        }
        if (r.chain) {
            int64_t m2 = INT64_MAX;
            for (int64_t d : deep)
                if (d >= 0 && d < m2)
                    m2 = d;
            // a first hop at offset 0 reads the vtable, that is a virtual call and not a field
            r.chain = m2 != INT64_MAX && adj + first > 0;
            r.off1 = adj + first;
            r.off2 = m2;
        }
        if (weak >= 0) {
            r.ok = true;
            r.ind = false;
            r.chain = false;
            r.off = adj + weak;
        }
        // off is the start of the content, url is where the inline copy found the url string inside it
        if (content && (m != INT64_MAX || strlea > 0)) {
            int64_t start = m != INT64_MAX ? m : strlea;
            r.ok = true;
            r.ind = false;
            r.chain = false;
            r.content = true;
            r.off = adj + start;
            r.url = m != INT64_MAX && strlea > m ? strlea - m : 0;
            return r;
        }
        // a string getter points the copy at the field
        if (strlea > 0 && !r.chain) {
            r.ok = true;
            r.ind = false;
            r.off = adj + strlea;
        }
        // a getter with calls or branches is trusted when the field is read through a saved copy of this
        int64_t ms = INT64_MAX;
        for (int64_t d : saved)
            if (d >= 0 && d < ms)
                ms = d;
        if (r.ind && !r.chain && ms != INT64_MAX) {
            r.ok = true;
            r.ind = false;
            r.off = adj + ms;
        }
        return r;
    };
    // code pages can change under us, so only a result seen twice is trusted
    Decoded a = run();
    Decoded b = run();
    if (a.ok != b.ok || a.ind != b.ind || a.chain != b.chain || a.mask != b.mask || a.off != b.off || a.off1 != b.off1 || a.off2 != b.off2 || a.known != b.known || a.adj != b.adj || a.url != b.url)
        return {};
    return a;
}
