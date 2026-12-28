#pragma once
#include <Zydis/Zydis.h>
#include <cstdint>
#include <vector>

// One decoded instruction of a function. All addresses are image RVAs.
struct LgcInsn {
    uint32_t rva = 0;
    ZydisDecodedInstruction insn{};
    ZydisDecodedOperand ops[ZYDIS_MAX_OPERAND_COUNT]{};
};

// ---- image helpers (RVA indexed, static bytes already cached in g_image) ----
bool lgc_section(const char* name, uint32_t& rva, uint32_t& size);
bool lgc_text(uint32_t& rva, uint32_t& size);
bool lgc_in_text(uint32_t rva);
uint8_t lgc_u8(uint32_t rva);
uint32_t lgc_u32(uint32_t rva);
uint64_t lgc_u64(uint32_t rva);
bool lgc_zero(uint32_t rva, uint32_t n);
bool lgc_find_cstr(const char* s, bool exact, uint32_t& out);

// ---- function helpers (.pdata first, padding heuristic as fallback) ----
struct LgcFunc {
    uint32_t begin = 0;
    uint32_t end = 0;
};
bool lgc_decode(uint32_t rva, LgcInsn& out);
bool lgc_func_bounds(uint32_t rva, LgcFunc& out);
uint32_t lgc_func_start(uint32_t rva);
uint32_t lgc_func_end(uint32_t fn);
uint32_t lgc_func_size(uint32_t fn);
std::vector<LgcInsn> lgc_disasm(uint32_t fn);
std::vector<uint32_t> lgc_callees(uint32_t fn);
std::vector<uint32_t> lgc_callers(uint32_t fn);

// ---- Zydis operand helpers ----
ZydisRegister lgc_reg_root(ZydisRegister r);
bool lgc_same_reg(ZydisRegister a, ZydisRegister b);
bool lgc_op_reg(const ZydisDecodedOperand& op, ZydisRegister r);
bool lgc_op_imm(const ZydisDecodedOperand& op, int64_t& val);

// ---- dynamic anchors (found from code shapes, never from hard-coded RVAs) ----
uint32_t lgc_find_lua_b();                    // luaB_collectgarbage RVA
uint32_t lgc_find_fullgc(uint32_t lua_b = 0); // luaC_fullgc RVA

struct LgcNewstate {
    uint32_t fn = 0;
    uint32_t g_off = 0;     // G = L + g_off (anchor, not an offsets.h field)
    uint32_t l_global = 0;  // LuaState::Global
    uint32_t gcpause = 0;
    uint32_t gcstepmul = 0;
    uint32_t gcstepsize = 0;
    uint32_t mainthread = 0;
};
LgcNewstate lgc_find_newstate();
