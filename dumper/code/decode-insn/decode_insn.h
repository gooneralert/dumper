#pragma once
#include <Zydis/Zydis.h>
#include <cstdint>

bool decode_insn(uint64_t addr, ZydisDecodedInstruction& insn, ZydisDecodedOperand* ops);
