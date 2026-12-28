#include "resolve/resolve-entity-draw/resolve_entity_draw.h"
#include "code/decode-insn/decode_insn.h"
#include "core/add-offset/add_offset.h"
#include "core/get-offset/get_offset.h"
#include "process/attach/attach.h"
#include "process/read-qword/read_qword.h"
#include <map>
#include <set>
#include <vector>

void resolve_entity_draw() {
    uint64_t fce = g_base + get_offset("FastClusterEntity", "VTableRva");
    ZydisDecodedInstruction insn;
    ZydisDecodedOperand ops[ZYDIS_MAX_OPERAND_COUNT];
    for (uint32_t s = 0; s < 48; s++) {
        uint64_t fn = read_qword(fce + s * 8);
        // registers that hold the entity, the queue bit test marks the draw function
        std::set<ZydisRegister> self = { ZYDIS_REGISTER_RCX };
        ZydisRegister qreg = ZYDIS_REGISTER_NONE, treg = ZYDIS_REGISTER_NONE, freg = ZYDIS_REGISTER_NONE, breg = ZYDIS_REGISTER_NONE;
        int64_t qdisp = 0, tdisp = 0, fdisp = 0;
        int qat = 0, tat = 0, fat = 0, tseen = 0;
        bool queue = false, tech = false, rec = false;
        std::vector<int64_t> hi, lo;
        std::map<ZydisRegister, int64_t> fld, idx;
        std::map<ZydisRegister, std::pair<int64_t, int64_t>> pool;
        ZydisRegister ldst = ZYDIS_REGISTER_NONE;
        int64_t lsrc = 0, stride = 0;
        uint64_t ea = fn;
        for (int i = 0; i < 700 && decode_insn(ea, insn, ops); i++, ea += insn.length) {
            bool load = insn.operand_count_visible > 1 && ops[0].type == ZYDIS_OPERAND_TYPE_REGISTER && ops[1].type == ZYDIS_OPERAND_TYPE_MEMORY && ops[1].mem.index == ZYDIS_REGISTER_NONE;
            if (insn.mnemonic == ZYDIS_MNEMONIC_MOV && load && ops[0].size == 32 && self.count(ops[1].mem.base) && !queue) {
                qreg = ops[0].reg.value;
                qdisp = ops[1].mem.disp.value;
                qat = i;
            } else if (insn.mnemonic == ZYDIS_MNEMONIC_BT && ops[1].type == ZYDIS_OPERAND_TYPE_REGISTER && ops[1].reg.value == qreg && i - qat < 6 && !queue) {
                queue = true;
                add_offset("FastClusterEntity", "RenderQueueId", qdisp);
            }
            if (!queue && i > 40)
                break;
            if (insn.mnemonic == ZYDIS_MNEMONIC_MOV && load && ops[0].size == 64 && self.count(ops[1].mem.base) && !tech) {
                treg = ops[0].reg.value;
                tdisp = ops[1].mem.disp.value;
                tat = i;
                tseen = 0;
            } else if (load && ops[1].mem.base == treg && i - tat < 5 && !tech) {
                // the technique array is a vector, its begin and end are read right after the pointer
                tseen |= ops[1].mem.disp.value == 0 ? 1 : ops[1].mem.disp.value == 8 ? 2 : 0;
                if (!ops[1].mem.disp.value)
                    breg = ops[0].reg.value;
                if (tseen == 3 && tdisp) {
                    tech = true;
                    add_offset("FastClusterEntity", "TechniqueArrayPtr", tdisp);
                    add_offset("TechniqueArray", "BeginOffset", 0);
                    add_offset("TechniqueArray", "EndOffset", 8);
                }
            }
            // the loop over the techniques steps its begin pointer by the size of one entry
            if (breg != ZYDIS_REGISTER_NONE && insn.mnemonic == ZYDIS_MNEMONIC_ADD && ops[0].type == ZYDIS_OPERAND_TYPE_REGISTER && ops[0].reg.value == breg && ops[1].type == ZYDIS_OPERAND_TYPE_IMMEDIATE && ops[1].imm.value.u >= 0x20) {
                add_offset("MaterialLayer", "Stride", ops[1].imm.value.u);
                breg = ZYDIS_REGISTER_NONE;
            }
            // the bounds are used as max - min
            if (insn.mnemonic == ZYDIS_MNEMONIC_MOVSS && load && self.count(ops[1].mem.base)) {
                freg = ops[0].reg.value;
                fdisp = ops[1].mem.disp.value;
                fat = i;
            } else if (insn.mnemonic == ZYDIS_MNEMONIC_SUBSS && ops[0].type == ZYDIS_OPERAND_TYPE_REGISTER && ops[0].reg.value == freg && i - fat < 3 && ops[1].type == ZYDIS_OPERAND_TYPE_MEMORY && self.count(ops[1].mem.base) && hi.size() < 3) {
                hi.push_back(fdisp);
                lo.push_back(ops[1].mem.disp.value);
            }
            // the primitive record is pool[context[index] * stride + base], the entity holds the index array and the context
            ZydisRegister dst = ZYDIS_REGISTER_NONE;
            if (ops[0].type == ZYDIS_OPERAND_TYPE_REGISTER && (ops[0].actions & ZYDIS_OPERAND_ACTION_MASK_WRITE))
                dst = ZydisRegisterGetLargestEnclosing(ZYDIS_MACHINE_MODE_LONG_64, ops[0].reg.value);
            ZydisRegister nf = ZYDIS_REGISTER_NONE, np = ZYDIS_REGISTER_NONE, ni = ZYDIS_REGISTER_NONE;
            int64_t nfv = 0, nic = 0;
            std::pair<int64_t, int64_t> npv;
            if (!rec && insn.mnemonic == ZYDIS_MNEMONIC_MOV && load && ops[1].mem.disp.value >= 0) {
                ZydisRegister b = ops[1].mem.base;
                if (ops[0].size == 64 && self.count(b)) {
                    nf = dst;
                    nfv = ops[1].mem.disp.value;
                } else if (ops[0].size == 64 && fld.count(b)) {
                    np = dst;
                    npv = { fld[b], ops[1].mem.disp.value };
                } else if (ops[0].size == 32 && fld.count(b) && !ops[1].mem.disp.value) {
                    ni = dst;
                    nic = fld[b];
                }
            } else if (!rec && insn.mnemonic == ZYDIS_MNEMONIC_LEA && ops[1].type == ZYDIS_OPERAND_TYPE_MEMORY && ops[1].mem.base == ops[1].mem.index && ops[1].mem.scale == 2 && idx.count(ops[1].mem.base)) {
                ldst = dst;
                lsrc = idx[ops[1].mem.base];
            } else if (!rec && ldst != ZYDIS_REGISTER_NONE && insn.mnemonic == ZYDIS_MNEMONIC_SHL && dst == ldst && ops[1].type == ZYDIS_OPERAND_TYPE_IMMEDIATE) {
                stride = 3 << ops[1].imm.value.u;
            } else if (!rec && stride && insn.mnemonic == ZYDIS_MNEMONIC_ADD && dst == ldst && ops[1].type == ZYDIS_OPERAND_TYPE_MEMORY && pool.count(ops[1].mem.base)) {
                rec = true;
                add_offset("FastClusterEntity", "PrimitiveIndexArrayPtr", lsrc);
                add_offset("FastClusterEntity", "ContextPtr", pool[ops[1].mem.base].first);
                add_offset("FastClusterEntity::Context", "PrimitivePoolPtr", pool[ops[1].mem.base].second);
                add_offset("FastClusterEntity::PrimitivePool", "ArrayBase", ops[1].mem.disp.value);
                add_offset("FastClusterEntity::PrimitiveRecord", "Stride", stride);
            }
            if (dst != ZYDIS_REGISTER_NONE) {
                fld.erase(dst);
                idx.erase(dst);
                pool.erase(dst);
                if (nf != ZYDIS_REGISTER_NONE)
                    fld[nf] = nfv;
                if (np != ZYDIS_REGISTER_NONE)
                    pool[np] = npv;
                if (ni != ZYDIS_REGISTER_NONE)
                    idx[ni] = nic;
            }
            if (ops[0].type == ZYDIS_OPERAND_TYPE_REGISTER && (ops[0].actions & ZYDIS_OPERAND_ACTION_MASK_WRITE) && insn.mnemonic != ZYDIS_MNEMONIC_CMP) {
                if (insn.mnemonic == ZYDIS_MNEMONIC_MOV && ops[1].type == ZYDIS_OPERAND_TYPE_REGISTER && self.count(ops[1].reg.value))
                    self.insert(ops[0].reg.value);
                else
                    self.erase(ops[0].reg.value);
            }
        }
        if (!queue)
            continue;
        static const char* const axis[] = { "X", "Y", "Z" };
        for (size_t k = 0; k < hi.size(); k++) {
            add_offset("FastClusterEntity", (std::string("BBoxMax") + axis[k]).c_str(), hi[k]);
            add_offset("FastClusterEntity", (std::string("BBoxMin") + axis[k]).c_str(), lo[k]);
        }
        return;
    }
}
