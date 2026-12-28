#pragma once
#include <cstdint>
#include <windows.h>

extern HANDLE g_proc;
extern uint64_t g_base;
extern uint32_t g_size;

bool attach();
