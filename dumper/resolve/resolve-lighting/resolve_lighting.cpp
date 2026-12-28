#include "resolve/resolve-lighting/resolve_lighting.h"
#include "code/decode-insn/decode_insn.h"
#include "core/add-offset/add_offset.h"
#include "core/get-offset/get_offset.h"
#include "instance/index-instances/index_instances.h"
#include "process/read-bytes/read_bytes.h"
#include "process/read-qword/read_qword.h"
#include "reflect/derive-func-layout/derive_func_layout.h"
#include "reflect/find-bound-func/find_bound_func.h"
#include <cmath>
#include <cstring>

void resolve_lighting() {
    // the sun direction is what the script function hands out
    uint64_t d = find_bound_func("Lighting", "GetSunDirection", "Vector3");
    auto insts = g_inst.find("Lighting");
    if (!d || insts == g_inst.end() || insts->second.empty())
        return;
    uint64_t ea = read_qword(d + g_m_fn);
    ZydisDecodedInstruction insn;
    ZydisDecodedOperand ops[ZYDIS_MAX_OPERAND_COUNT];
    int64_t sun = INT64_MAX;
    for (int i = 0; i < 16 && decode_insn(ea, insn, ops) && insn.mnemonic != ZYDIS_MNEMONIC_RET; i++, ea += insn.length)
        for (int k = 0; k < insn.operand_count_visible; k++)
            if (ops[k].type == ZYDIS_OPERAND_TYPE_MEMORY && ops[k].mem.base == ZYDIS_REGISTER_RCX && ops[k].mem.disp.value >= 0 && ops[k].mem.disp.value < sun)
                sun = ops[k].mem.disp.value;
    float v[0x100];
    if (sun == INT64_MAX || sun < 0x40 || sun + 0x18 > (int64_t)sizeof(v) || !read_bytes(insts->second[0], v, sizeof(v)))
        return;
    int s = (int)(sun / 4);
    add_offset("Lighting", "SunPosition", sun);
    add_offset("LightingParameters", "TrueSunPosition", sun);
    auto unit = [&](int i) { return std::fabs(v[i] * v[i] + v[i + 1] * v[i + 1] + v[i + 2] * v[i + 2] - 1.f) < 1e-3f; };
    auto color = [&](int i) { return v[i] >= 0 && v[i] <= 16 && v[i + 1] >= 0 && v[i + 1] <= 16 && v[i + 2] >= 0 && v[i + 2] <= 16; };
    // the moon direction follows the sun direction
    if (!unit(s + 3))
        return;
    add_offset("Lighting", "MoonPosition", (s + 3) * 4);
    add_offset("LightingParameters", "TrueMoonPosition", (s + 3) * 4);
    // the light direction is a copy of the sun or the moon direction, the source index sits between it and the sun
    for (int i = s - 4; i >= s - 16; i--) {
        if (memcmp(v + i, v + s, 12) && memcmp(v + i, v + s + 3, 12))
            continue;
        add_offset("Lighting", "LightDirection", i * 4);
        add_offset("LightingParameters", "LightDirection", i * 4);
        if (i + 4 == s) {
            add_offset("Lighting", "Source", (s - 1) * 4);
            add_offset("LightingParameters", "Source", (s - 1) * 4);
        }
        // the light color comes right before it, the sky ambient before that
        if (color(i - 3)) {
            add_offset("Lighting", "LightColor", (i - 3) * 4);
            add_offset("LightingParameters", "LightColor", (i - 3) * 4);
            if (color(i - 6)) {
                add_offset("Lighting", "GradientTop", (i - 6) * 4);
                add_offset("LightingParameters", "SkyAmbient", (i - 6) * 4);
            }
        }
        break;
    }
    if (get_offset("Lighting", "GeographicLatitude"))
        add_offset("LightingParameters", "GeographicLatitude", get_offset("Lighting", "GeographicLatitude"));
}
