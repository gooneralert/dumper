#include "resolve/resolve-part-cluster-update/resolve_part_cluster_update.h"
#include "code/decode-insn/decode_insn.h"
#include "core/add-offset/add_offset.h"
#include "core/get-offset/get_offset.h"
#include "process/attach/attach.h"
#include "process/read-qword/read_qword.h"

void resolve_part_cluster_update() {
    uint64_t vt = get_offset("PartCluster", "VTableRva");
    uint64_t cluster = get_offset("PartCluster", "Cluster");
    if (!vt || !cluster)
        return;
    uint64_t found = 0;
    int n = 0;
    for (int i = 0; i < 24; i++) {
        uint64_t fn = read_qword(g_base + vt + (uint64_t)i * 8);
        if (fn < g_base || fn - g_base >= g_size)
            continue;
        uint64_t ea = fn;
        ZydisDecodedInstruction insn;
        ZydisDecodedOperand ops[ZYDIS_MAX_OPERAND_COUNT];
        ZydisRegister held = ZYDIS_REGISTER_NONE;
        int held_at = -1;
        bool hit = false;
        for (int k = 0; k < 48 && !hit && decode_insn(ea, insn, ops); k++) {
            if (insn.mnemonic == ZYDIS_MNEMONIC_LEA && ops[0].type == ZYDIS_OPERAND_TYPE_REGISTER && ops[1].type == ZYDIS_OPERAND_TYPE_MEMORY && ops[1].mem.disp.value == (int64_t)cluster) {
                held = ops[0].reg.value;
                held_at = k;
            } else if (held != ZYDIS_REGISTER_NONE && k - held_at < 12 && insn.mnemonic == ZYDIS_MNEMONIC_MOVUPS && ops[1].type == ZYDIS_OPERAND_TYPE_MEMORY && ops[1].mem.base == held) {
                hit = true;
            }
            if (insn.mnemonic == ZYDIS_MNEMONIC_RET)
                break;
            ea += insn.length;
        }
        if (!hit)
            continue;
        n++;
        found = fn - g_base;
    }
    if (n == 1)
        add_offset("PartCluster", "Update", found);
}
