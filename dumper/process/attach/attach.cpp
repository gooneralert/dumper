#include "process/attach/attach.h"
#include <psapi.h>
#include <tlhelp32.h>
#include <wchar.h>

HANDLE g_proc;
uint64_t g_base;
uint32_t g_size;

bool attach() {
    PROCESSENTRY32W pe{};
    pe.dwSize = sizeof(pe);
    DWORD pid = 0;
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    for (BOOL ok = Process32FirstW(snap, &pe); ok; ok = Process32NextW(snap, &pe)) {
        if (!_wcsicmp(pe.szExeFile, L"RobloxPlayerBeta.exe")) {
            pid = pe.th32ProcessID;
            break;
        }
    }
    CloseHandle(snap);
    g_proc = OpenProcess(PROCESS_VM_READ | PROCESS_QUERY_INFORMATION, FALSE, pid);
    if (!g_proc)
        return false;
    HMODULE mod = nullptr;
    DWORD need = 0;
    EnumProcessModules(g_proc, &mod, sizeof(mod), &need);
    MODULEINFO mi{};
    GetModuleInformation(g_proc, mod, &mi, sizeof(mi));
    g_base = (uint64_t)mi.lpBaseOfDll;
    g_size = mi.SizeOfImage;
    return true;
}
