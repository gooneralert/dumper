#include "process/module-range/module_range.h"
#include "process/attach/attach.h"
#include <psapi.h>
#include <wchar.h>

bool module_range(const wchar_t* name, uint64_t& base, uint64_t& size) {
    HMODULE mods[1024];
    DWORD need = 0;
    if (!EnumProcessModules(g_proc, mods, sizeof(mods), &need))
        return false;
    for (DWORD i = 0; i < need / sizeof(HMODULE) && i < 1024; i++) {
        wchar_t n[MAX_PATH];
        if (!GetModuleBaseNameW(g_proc, mods[i], n, MAX_PATH) || _wcsicmp(n, name))
            continue;
        MODULEINFO mi{};
        GetModuleInformation(g_proc, mods[i], &mi, sizeof(mi));
        base = (uint64_t)mi.lpBaseOfDll;
        size = mi.SizeOfImage;
        return true;
    }
    return false;
}
