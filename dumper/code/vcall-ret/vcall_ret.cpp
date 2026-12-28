#include "code/vcall-ret/vcall_ret.h"
#include "code/decode-insn/decode_insn.h"
#include <set>

uint64_t vcall_ret(uint64_t fn, uint32_t disp) {
    ZydisDecodedInstruction insn;
    ZydisDecodedOperand ops[ZYDIS_MAX_OPERAND_COUNT];
    // registers holding a vtable pointer, loaded from the first qword of an object
    std::set<ZydisRegister> vp;
    int armed = 0;
    bool pad = false;
    for (int i = 0; i < 1500; i++) {
        // jump tables sit inside the body, resync past bytes that do not decode
        if (!decode_insn(fn, insn, ops)) {
            fn++;
            continue;
        }
        if (insn.mnemonic == ZYDIS_MNEMONIC_INT3) {
            if (pad)
                break;
            pad = true;
        } else {
            pad = false;
        }
        for (int k = 0; k < insn.operand_count_visible; k++)
            if (ops[k].type == ZYDIS_OPERAND_TYPE_MEMORY && vp.count(ops[k].mem.base) && ops[k].mem.disp.value == disp)
                armed = 8;
        // a virtual call is the next call after that slot load
        if (armed && insn.mnemonic == ZYDIS_MNEMONIC_CALL)
            return fn + insn.length;
        if (armed)
            armed--;
        if (ops[0].type == ZYDIS_OPERAND_TYPE_REGISTER && (ops[0].actions & ZYDIS_OPERAND_ACTION_MASK_WRITE)) {
            bool load = insn.mnemonic == ZYDIS_MNEMONIC_MOV && ops[0].size == 64 && ops[1].type == ZYDIS_OPERAND_TYPE_MEMORY && ops[1].mem.index == ZYDIS_REGISTER_NONE && ops[1].mem.disp.value == 0 && ops[1].mem.base != ZYDIS_REGISTER_RSP && ops[1].mem.base != ZYDIS_REGISTER_RIP;
            vp.erase(ops[0].reg.value);
            if (load)
                vp.insert(ops[0].reg.value);
        }
        fn += insn.length;
    }
    return 0;
}
