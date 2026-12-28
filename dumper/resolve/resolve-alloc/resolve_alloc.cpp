#include "resolve/resolve-alloc/resolve_alloc.h"
#include "code/find-bytes/find_bytes.h"
#include "code/function-start/function_start.h"
#include "core/add-offset/add_offset.h"
#include "core/get-offset/get_offset.h"

void resolve_alloc() {
    // lock inc [rcx+8]; ret
    std::vector<uint32_t> add = find_bytes("F0 FF 41 08 C3");
    if (!add.empty())
        add_offset("Alloc", "SharedAddRef", add[0]);
    // mov edi,-1; mov rbx,rcx; mov eax,edi; lock xadd [rcx+8],eax; cmp eax,1
    std::vector<uint32_t> rel = find_bytes("BF FF FF FF FF 48 8B D9 8B C7 F0 0F C1 41 08 83 F8 01");
    if (!rel.empty())
        add_offset("Alloc", "SharedRelease", function_start(rel[0]));
    // sub rsp,48h; call new; test rax,rax; jz throw; add rsp,48h; ret
    std::vector<uint32_t> mal = find_bytes("48 83 EC 48 E8 ?? ?? ?? ?? 48 85 C0 74 05 48 83 C4 48 C3");
    uint32_t release = (uint32_t)get_offset("Alloc", "SharedRelease");
    uint32_t pick = 0;
    for (uint32_t m : mal)
        if (m < release && m > pick)
            pick = m;
    if (pick)
        add_offset("Alloc", "Malloc", pick);
}
