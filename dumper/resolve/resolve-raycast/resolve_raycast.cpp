#include "resolve/resolve-raycast/resolve_raycast.h"
#include "code/decode-insn/decode_insn.h"
#include "core/add-offset/add_offset.h"
#include "image/find-section/find_section.h"
#include "image/load-image/load_image.h"
#include "process/attach/attach.h"
#include "process/read-qword/read_qword.h"
#include "reflect/derive-func-layout/derive_func_layout.h"
#include "reflect/find-bound-func/find_bound_func.h"
#include <cstring>
#include <map>
#include <string>
#include <vector>

void resolve_raycast() {
    uint32_t rr = 0, rs = 0, tr = 0, ts = 0;
    if (!find_section(".rdata", rr, rs) || !find_section(".text", tr, ts))
        return;
    const uint8_t* d = g_image.data();
    auto text = [&](const char* r, uint64_t a) -> bool {
        size_t n = strlen(r);
        ZydisDecodedInstruction insn;
        ZydisDecodedOperand ops[ZYDIS_MAX_OPERAND_COUNT];
        for (int i = 0; i < 200 && decode_insn(a, insn, ops); i++) {
            if (insn.mnemonic == ZYDIS_MNEMONIC_LEA && ops[1].type == ZYDIS_OPERAND_TYPE_MEMORY && ops[1].mem.base == ZYDIS_REGISTER_RIP) {
                uint64_t t = a + insn.length + ops[1].mem.disp.value;
                if (t >= g_base && t - g_base + n + 1 <= g_size && !memcmp(d + (t - g_base), r, n + 1))
                    return true;
            }
            a += insn.length;
        }
        return false;
    };
    // the lua property table is pairs of a name and its getter
    auto cstr = [&](uint64_t p) -> const char* {
        if (p < g_base || p - g_base < rr || p - g_base >= rr + rs)
            return nullptr;
        const char* s = (const char*)(d + (p - g_base));
        size_t n = strnlen(s, 64);
        if (!n || n == 64)
            return nullptr;
        return s;
    };
    std::map<std::string, uint64_t> off, end;
    std::map<std::string, bool> wide;
    for (uint32_t at = rr; at + 16 <= rr + rs; at += 8) {
        const char* anchor = cstr(*(const uint64_t*)(d + at));
        if (!anchor || (strcmp(anchor, "IgnoreWater") && strcmp(anchor, "Position")))
            continue;
        uint64_t fn0 = *(const uint64_t*)(d + at + 8);
        if (fn0 < g_base + tr || fn0 >= g_base + tr + ts)
            continue;
        uint32_t b = at;
        while (b >= rr + 16 && cstr(*(const uint64_t*)(d + b - 16)) && *(const uint64_t*)(d + b - 8) >= g_base + tr && *(const uint64_t*)(d + b - 8) < g_base + tr + ts)
            b -= 16;
        for (uint32_t e = b; e + 16 <= rr + rs; e += 16) {
            const char* name = cstr(*(const uint64_t*)(d + e));
            uint64_t fn = *(const uint64_t*)(d + e + 8);
            if (!name || fn < g_base + tr || fn >= g_base + tr + ts)
                break;
            const char* kind = text("RaycastResult", fn) ? "RaycastResult" : text("RaycastParams", fn) ? "RaycastParams" : nullptr;
            if (!kind)
                continue;
            std::map<ZydisRegister, int64_t> reg;
            ZydisRegister slot = ZYDIS_REGISTER_NONE;
            bool live = true;
            uint64_t a = fn;
            ZydisDecodedInstruction insn;
            ZydisDecodedOperand ops[ZYDIS_MAX_OPERAND_COUNT];
            std::vector<std::pair<int64_t, int>> hits;
            for (int i = 0; i < 200 && live && decode_insn(a, insn, ops); i++) {
                if (insn.mnemonic == ZYDIS_MNEMONIC_CALL)
                    live = false;
                if (insn.mnemonic == ZYDIS_MNEMONIC_CMP && ops[1].type == ZYDIS_OPERAND_TYPE_IMMEDIATE && ops[1].imm.value.u == 9 && ops[0].type == ZYDIS_OPERAND_TYPE_MEMORY && ops[0].mem.disp.value == 0xc)
                    slot = ops[0].mem.base;
                bool dst = ops[0].type == ZYDIS_OPERAND_TYPE_REGISTER && (ops[0].actions & ZYDIS_OPERAND_ACTION_MASK_WRITE);
                if (insn.meta.category == ZYDIS_CATEGORY_CMOV) {
                } else if (insn.mnemonic == ZYDIS_MNEMONIC_MOV && dst && ops[1].type == ZYDIS_OPERAND_TYPE_MEMORY && ops[1].mem.base == slot && ops[1].mem.disp.value == 0 && ops[1].size == 64) {
                    reg[ops[0].reg.value] = 0;
                } else if (insn.mnemonic == ZYDIS_MNEMONIC_LEA && dst && ops[1].type == ZYDIS_OPERAND_TYPE_MEMORY && ops[1].mem.index == ZYDIS_REGISTER_NONE && reg.count(ops[1].mem.base)) {
                    reg[ops[0].reg.value] = reg[ops[1].mem.base] + ops[1].mem.disp.value;
                } else if (insn.mnemonic == ZYDIS_MNEMONIC_MOV && dst && ops[1].type == ZYDIS_OPERAND_TYPE_REGISTER && reg.count(ops[1].reg.value)) {
                    reg[ops[0].reg.value] = reg[ops[1].reg.value];
                } else if (insn.mnemonic == ZYDIS_MNEMONIC_ADD && dst && ops[1].type == ZYDIS_OPERAND_TYPE_IMMEDIATE && reg.count(ops[0].reg.value)) {
                    reg[ops[0].reg.value] += (int64_t)ops[1].imm.value.s;
                } else if (dst && reg.count(ops[0].reg.value)) {
                    reg.erase(ops[0].reg.value);
                }
                for (int k = 0; k < insn.operand_count_visible && live && insn.mnemonic != ZYDIS_MNEMONIC_LEA; k++) {
                    if (ops[k].type != ZYDIS_OPERAND_TYPE_MEMORY || !reg.count(ops[k].mem.base))
                        continue;
                    int64_t o = reg[ops[k].mem.base] + ops[k].mem.disp.value - 0x10;
                    if (o < 0 || o >= 0x80 || (reg[ops[k].mem.base] == 0 && ops[k].mem.disp.value == 3))
                        continue;
                    hits.push_back({ o, (int)ops[k].size / 8 });
                }
                if (insn.mnemonic == ZYDIS_MNEMONIC_CALL)
                    for (ZydisRegister r : { ZYDIS_REGISTER_RDX, ZYDIS_REGISTER_R8 })
                        if (reg.count(r) && reg[r] > 0x10)
                            hits.push_back({ reg[r] - 0x10, 0 });
                a += insn.length;
            }
            if (hits.empty())
                continue;
            int64_t m = 0x80, top = 0;
            bool sized = false;
            for (auto h : hits) {
                if (h.first < m)
                    m = h.first;
                if (h.second && h.first + h.second > top)
                    top = h.first + h.second;
            }
            for (auto h : hits)
                sized |= h.second != 0 && h.first == m;
            std::string key = std::string(kind) + "." + name;
            if (off.count(key) && (!wide[key] || !sized))
                continue;
            bool addr = !sized;
            off[key] = (uint64_t)m;
            end[std::string(kind) + "." + name] = (uint64_t)top;
            wide[std::string(kind) + "." + name] = addr;
        }
    }
    for (const char* n : { "IgnoreWater", "BruteForceAllSlow", "RespectCanCollide", "FilterType", "CollisionGroup" })
        if (off.count(std::string("RaycastParams.") + n))
            add_offset("LuaRaycastParams", n, off["RaycastParams." + std::string(n)]);
    uint64_t pend = 0;
    for (const auto& kv : end)
        if (kv.first.compare(0, 14, "RaycastParams.") == 0 && kv.second > pend)
            pend = kv.second;
    if (pend)
        add_offset("LuaRaycastParams", "Size", (pend + 7) & ~7ull);
    for (const char* n : { "Position", "Normal", "Material", "Distance", "Instance" })
        if (off.count(std::string("RaycastResult.") + n))
            add_offset("RaycastResult", n, off["RaycastResult." + std::string(n)]);
    auto inst = off.find("RaycastResult.Instance");
    uint64_t desc = find_bound_func("WorldRoot", "Raycast", "LuaRaycastParams");
    if (inst == off.end() || !wide["RaycastResult.Instance"] || !desc)
        return;
    // the bound function writes the optional flag just past the result, 1 when it hit and 0 when it missed
    uint64_t hit = inst->second + 2 * sizeof(void*);
    bool yes = false, no = false;
    uint64_t a = read_qword(desc + g_m_fn);
    ZydisDecodedInstruction insn;
    ZydisDecodedOperand ops[ZYDIS_MAX_OPERAND_COUNT];
    for (int i = 0; i < 2500 && decode_insn(a, insn, ops); i++, a += insn.length)
        if (insn.mnemonic == ZYDIS_MNEMONIC_MOV && ops[0].type == ZYDIS_OPERAND_TYPE_MEMORY && ops[0].size == 8 && ops[0].mem.disp.value == (int64_t)hit && ops[1].type == ZYDIS_OPERAND_TYPE_IMMEDIATE) {
            yes |= ops[1].imm.value.u == 1;
            no |= ops[1].imm.value.u == 0;
        }
    if (yes && no) {
        add_offset("RaycastResult", "Hit", hit);
        add_offset("RaycastResult", "Size", (hit + sizeof(void*)) & ~(sizeof(void*) - 1));
    }
}
