#include "resolve/resolve-chams/resolve_chams.h"
#include "code/decode-insn/decode_insn.h"
#include "code/frame-size/frame_size.h"
#include "code/vcall-ret/vcall_ret.h"
#include "core/add-offset/add_offset.h"
#include "core/get-offset/get_offset.h"
#include "process/attach/attach.h"
#include "process/read-qword/read_qword.h"

void resolve_chams() {
    uint64_t dcc = g_base + get_offset("DeviceContextD3D11", "VTableRva");
    uint64_t fce = g_base + get_offset("FastClusterEntity", "VTableRva");
    uint32_t ps = (uint32_t)get_offset("D3D11Context", "PSSetShader") * 8;
    uint32_t vs = (uint32_t)get_offset("D3D11Context", "VSSetShader") * 8;
    uint32_t topo = (uint32_t)get_offset("D3D11Context", "IASetPrimitiveTopology") * 8;
    // the wrapper that rebinds shaders calls both VSSetShader and PSSetShader of the real context
    uint32_t set_slot = 0, draw_slot = 0, desc_slot = 0;
    for (uint32_t s = 1; s < 48 && !set_slot; s++) {
        uint64_t fn = read_qword(dcc + s * 8);
        uint64_t ret = vcall_ret(fn, ps);
        if (!ret || !vcall_ret(fn, vs))
            continue;
        set_slot = s;
        add_offset("DeviceContextD3D11", "SetProgramSlot", s);
        add_offset("DeviceContextD3D11", "SetProgramPsRet", ret - g_base);
        add_offset("DeviceContextD3D11", "SetProgramCallerStep", frame_size(fn));
    }
    // the draw wrapper sets the primitive topology
    for (uint32_t s = 1; s < 48 && !draw_slot; s++)
        if (s != set_slot && vcall_ret(read_qword(dcc + s * 8), topo))
            draw_slot = s;
    if (!draw_slot)
        return;
    add_offset("DeviceContextD3D11", "DrawSlot", draw_slot);
    // the descriptor draw unpacks a descriptor and calls the draw wrapper through the vtable
    for (uint32_t s = 1; s < 48 && !desc_slot; s++) {
        uint64_t fn = read_qword(dcc + s * 8);
        uint64_t ret = vcall_ret(fn, draw_slot * 8);
        if (s == draw_slot || !ret)
            continue;
        desc_slot = s;
        add_offset("DeviceContextD3D11", "DrawByDescSlot", s);
        add_offset("NativeChams", "DrawWrapperRet", ret - g_base);
        add_offset("NativeChams", "WrapperRetStep", frame_size(fn));
        // the descriptor starts with the geometry pointer, loaded as mov rdx,[rdx]
        ZydisDecodedInstruction insn;
        ZydisDecodedOperand ops[ZYDIS_MAX_OPERAND_COUNT];
        for (uint64_t ea = fn; ea < ret && decode_insn(ea, insn, ops); ea += insn.length)
            if (insn.mnemonic == ZYDIS_MNEMONIC_MOV && ops[0].type == ZYDIS_OPERAND_TYPE_REGISTER && ops[0].reg.value == ZYDIS_REGISTER_RDX && ops[1].type == ZYDIS_OPERAND_TYPE_MEMORY && ops[1].mem.base == ZYDIS_REGISTER_RDX) {
                add_offset("NativeChams", "DescGeometry", ops[1].mem.disp.value);
                break;
            }
    }
    if (!desc_slot)
        return;
    // the entity draw calls the descriptor draw with rdx = [item + descriptor offset]
    for (uint32_t s = 1; s < 48; s++) {
        uint64_t fn = read_qword(fce + s * 8);
        uint64_t ret = vcall_ret(fn, desc_slot * 8);
        if (!ret)
            continue;
        add_offset("NativeChams", "EntityDrawRet", ret - g_base);
        ZydisDecodedInstruction insn;
        ZydisDecodedOperand ops[ZYDIS_MAX_OPERAND_COUNT];
        ZydisRegister item = ZYDIS_REGISTER_NONE;
        int64_t desc = 0;
        for (uint64_t ea = fn; ea < ret && decode_insn(ea, insn, ops); ea += insn.length)
            if (insn.mnemonic == ZYDIS_MNEMONIC_MOV && ops[0].type == ZYDIS_OPERAND_TYPE_REGISTER && ops[0].reg.value == ZYDIS_REGISTER_RDX && ops[1].type == ZYDIS_OPERAND_TYPE_MEMORY && ops[1].mem.base != ZYDIS_REGISTER_RSP) {
                item = ops[1].mem.base;
                desc = ops[1].mem.disp.value;
            }
        // the draw thunk keeps its saved registers in this order
        static const ZydisRegister saved[] = { ZYDIS_REGISTER_R14, ZYDIS_REGISTER_R13, ZYDIS_REGISTER_R12, ZYDIS_REGISTER_RDI, ZYDIS_REGISTER_RSI, ZYDIS_REGISTER_RBX };
        for (uint32_t k = 0; k < 6; k++)
            if (saved[k] == item)
                add_offset("NativeChams", "ItemSlot", k * 8);
        add_offset("NativeChams", "ItemDesc", desc);
        return;
    }
}
