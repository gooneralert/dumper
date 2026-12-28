#include "image/find-section/find_section.h"
#include "image/load-image/load_image.h"
#include <cstring>
#include <windows.h>

bool find_section(const char* name, uint32_t& rva, uint32_t& size) {
    auto dos = (const IMAGE_DOS_HEADER*)g_image.data();
    auto nt = (const IMAGE_NT_HEADERS64*)(g_image.data() + dos->e_lfanew);
    const IMAGE_SECTION_HEADER* sec = IMAGE_FIRST_SECTION(nt);
    for (WORD i = 0; i < nt->FileHeader.NumberOfSections; i++) {
        if (strncmp((const char*)sec[i].Name, name, 8))
            continue;
        rva = sec[i].VirtualAddress;
        size = sec[i].Misc.VirtualSize;
        return true;
    }
    return false;
}
