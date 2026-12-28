#include "code/frame-size/frame_size.h"
#include "code/decode-insn/decode_insn.h"

uint32_t frame_size(uint64_t fn) {
    ZydisDecodedInstruction insn;
    ZydisDecodedOperand ops[ZYDIS_MAX_OPERAND_COUNT];
    uint32_t pushes = 0, sub = 0;
    for (int i = 0; i < 16 && decode_insn(fn, insn, ops); i++) {
        if (insn.mnemonic == ZYDIS_MNEMONIC_PUSH) {
            pushes++;
        } else if (insn.mnemonic == ZYDIS_MNEMONIC_SUB && ops[0].type == ZYDIS_OPERAND_TYPE_REGISTER && ops[0].reg.value == ZYDIS_REGISTER_RSP && ops[1].type == ZYDIS_OPERAND_TYPE_IMMEDIATE) {
            sub = (uint32_t)ops[1].imm.value.u;
            break;
        } else if (insn.mnemonic == ZYDIS_MNEMONIC_CALL || insn.mnemonic == ZYDIS_MNEMONIC_RET) {
            break;
        }
        fn += insn.length;
    }
    // distance from a callee return address to the one of this function
    return sub + 8 * pushes + 8;
}
