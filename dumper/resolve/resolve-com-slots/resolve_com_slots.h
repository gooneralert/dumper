#pragma once
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

void resolve_com_slots(void (*add)(const char* ns, const char* name, uint64_t value));

#ifdef __cplusplus
}
#endif
