#include "resolve/resolve-player-user-id/resolve_player_user_id.h"
#include "code/decode-insn/decode_insn.h"
#include "core/add-offset/add_offset.h"
#include "instance/index-instances/index_instances.h"
#include "process/read-qword/read_qword.h"
#include "process/read-rstr/read_rstr.h"
#include "reflect/derive-accessor-layout/derive_accessor_layout.h"
#include "reflect/derive-class-layout/derive_class_layout.h"
#include "reflect/derive-member-layout/derive_member_layout.h"
#include "reflect/scan-members/scan_members.h"
#include "rtti/rtti-of/rtti_of.h"
#include <vector>

void resolve_player_user_id() {
    uint64_t getter = 0;
    for (const Member& m : g_members) {
        if (m.rtti.find("PropDescriptor@V") == std::string::npos)
            continue;
        if (read_rstr(read_qword(read_qword(m.addr + g_m_owner) + g_cd_name)) != "Player")
            continue;
        if (read_rstr(read_qword(m.addr + g_m_name)) != "UserId")
            continue;
        for (uint32_t o = g_m_acc; o < g_m_acc + 0x20 && !getter; o += 8) {
            uint64_t p = read_qword(m.addr + o);
            const std::string* r = rtti_of(p);
            if (r && (r->find("GetSetImpl") != std::string::npos || r->find("GetImpl") != std::string::npos) && r->find("Style") == std::string::npos)
                getter = read_qword(p + g_acc_get);
        }
    }
    if (!getter)
        return;
    int64_t imm = 0;
    ZydisDecodedInstruction insn;
    ZydisDecodedOperand ops[ZYDIS_MAX_OPERAND_COUNT];
    for (int i = 0; i < 40 && decode_insn(getter, insn, ops); i++, getter += insn.length) {
        if (insn.mnemonic == ZYDIS_MNEMONIC_SUB && ops[1].type == ZYDIS_OPERAND_TYPE_IMMEDIATE && ops[1].imm.value.u > 0x100000)
            imm = (int64_t)ops[1].imm.value.u;
        if (insn.mnemonic == ZYDIS_MNEMONIC_RET)
            break;
    }
    auto players = g_inst.find("Player");
    if (!imm || players == g_inst.end() || players->second.empty())
        return;
    const uint32_t n = 0x100;
    std::vector<uint64_t> buf(players->second.size() * n);
    size_t rows = 0;
    for (uint64_t p : players->second) {
        for (uint32_t o = 0; o < n; o++)
            buf[rows * n + o] = read_qword(p + o * 8);
        rows++;
        if (rows == 16)
            break;
    }
    uint32_t best = 0;
    bool any = false;
    for (uint32_t a = 0x10; a < n; a++) {
        for (uint32_t b = 0x10; b < n; b++) {
            if (a == b)
                continue;
            int good = 0, bad = 0;
            for (size_t i = 0; i < rows; i++) {
                uint64_t av = buf[i * n + a], bv = buf[i * n + b];
                if (!av)
                    continue;
                if (av > 10000 && bv - av == (uint64_t)imm)
                    good++;
                else
                    bad++;
            }
            if (good < 3 || bad)
                continue;
            if (!any || a * 8 < best) {
                any = true;
                best = a * 8;
            }
        }
    }
    if (any)
        add_offset("Player", "UserId", best);
}
