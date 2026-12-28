#pragma once
#include <cstdint>

extern uint32_t g_i_cd;
extern uint32_t g_i_children;
extern uint32_t g_i_stride;
extern uint64_t g_dm;
extern uint64_t g_ws;

void derive_instance_layout();
