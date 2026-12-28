#pragma once
#include <cstdint>

extern uint32_t g_acc_get;
extern uint32_t g_acc_set;
extern uint32_t g_slot_get;
extern uint32_t g_slot_set;

void derive_accessor_layout();
