#include "reflect/derive-accessor-layout/derive_accessor_layout.h"
#include "code/decode-insn/decode_insn.h"
#include "core/add-offset/add_offset.h"
#include "image/find-section/find_section.h"
#include "process/attach/attach.h"
#include "process/read-qword/read_qword.h"
#include "reflect/derive-member-layout/derive_member_layout.h"
#include "reflect/scan-members/scan_members.h"
#include "rtti/rtti-of/rtti_of.h"
#include <map>
#include <utility>
#include <vector>

uint32_t g_acc_get;
uint32_t g_acc_set;
uint32_t g_slot_get;
uint32_t g_slot_set;

void derive_accessor_layout() {
    uint32_t trva = 0, tsize = 0;
    find_section(".text", trva, tsize);
    std::vector<uint64_t> accs;
    std::map<std::pair<uint32_t, uint32_t>, int> pairs;
    for (const Member& m : g_members) {
        if (m.rtti.find("PropDescriptor@V") == std::string::npos)
            continue;
        uint64_t acc = read_qword(m.addr + g_m_acc);
        const std::string* r = rtti_of(acc);
        if (!r || r->find("GetSetImpl") == std::string::npos || r->find("Style") != std::string::npos)
            continue;
        std::vector<uint32_t> code;
        for (uint32_t o = 8; o < 0x40; o += 8) {
            uint64_t p = read_qword(acc + o);
            if (p >= g_base + trva && p < g_base + trva + tsize)
                code.push_back(o);
        }
        if (code.size() < 2)
            continue;
        pairs[{ code[0], code[1] }]++;
        accs.push_back(acc);
    }
    int top = 0;
    for (const auto& kv : pairs)
        if (kv.second > top) {
            top = kv.second;
            g_acc_get = kv.first.first;
            g_acc_set = kv.first.second;
        }
    std::map<uint32_t, int> gets, sets;
    ZydisDecodedInstruction insn;
    ZydisDecodedOperand ops[ZYDIS_MAX_OPERAND_COUNT];
    for (size_t n = 0; n < accs.size() && n < 200; n++) {
        uint64_t vt = read_qword(accs[n]);
        bool got_get = false, got_set = false;
        for (uint32_t slot = 0; slot < 10; slot++) {
            uint64_t ea = read_qword(vt + slot * 8);
            for (int i = 0; i < 10 && decode_insn(ea, insn, ops); i++) {
                int64_t disp = -1;
                for (int k = 0; k < insn.operand_count_visible; k++)
                    if (ops[k].type == ZYDIS_OPERAND_TYPE_MEMORY && ops[k].mem.base == ZYDIS_REGISTER_RCX)
                        disp = ops[k].mem.disp.value;
                if (disp == g_acc_get && !got_get) {
                    gets[slot]++;
                    got_get = true;
                } else if (disp == g_acc_set && !got_set) {
                    sets[slot]++;
                    got_set = true;
                }
                if (disp >= 0)
                    break;
                ea += insn.length;
            }
        }
    }
    top = 0;
    for (const auto& kv : gets)
        if (kv.second > top) {
            top = kv.second;
            g_slot_get = kv.first;
        }
    top = 0;
    for (const auto& kv : sets)
        if (kv.second > top) {
            top = kv.second;
            g_slot_set = kv.first;
        }
    add_offset("Reflection", "AccessorGet", g_slot_get * 8);
    add_offset("Reflection", "AccessorSet", g_slot_set * 8);
}
