#pragma once
#include <cstdint>

bool find_rtti_pointer_sub(uint64_t obj, const char* sub, uint32_t max, uint32_t nth, uint32_t& off);
