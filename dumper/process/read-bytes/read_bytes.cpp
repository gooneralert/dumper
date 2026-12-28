#include "process/read-bytes/read_bytes.h"
#include "process/attach/attach.h"

bool read_bytes(uint64_t addr, void* out, size_t n) {
    SIZE_T got = 0;
    return ReadProcessMemory(g_proc, (LPCVOID)addr, out, n, &got) && got == n;
}
