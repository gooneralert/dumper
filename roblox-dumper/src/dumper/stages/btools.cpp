#include "dumper/dumper.h"
#include "dumper/stages/registry.h"
#include "process/helpers/helpers.h"
#include "process/memory/memory.h"
#include "process/process.h"
#include "process/rtti/rtti.h"
#include "process/xref/xref.h"
#include <Zydis/Zydis.h>
#include <algorithm>
#include <array>
#include <cstring>
#include <map>
#include <optional>
#include <spdlog/spdlog.h>
#include <string>
#include <unordered_map>
#include <vector>

namespace dumper::stages::btools {

namespace {

// ---------------------------------------------------------------------------
// Small disassembly helpers
// ---------------------------------------------------------------------------

struct DecodedInsn {
    uintptr_t addr = 0;
    ZydisDecodedInstruction inst{};
    ZydisDecodedOperand ops[ZYDIS_MAX_OPERAND_COUNT]{};
};

auto disassemble_range(uintptr_t start, size_t size) -> std::vector<DecodedInsn> {
    const auto buffer = process::Memory::read_bytes_resilient(start, size);
    if (buffer.empty()) {
        return {};
    }

    std::vector<DecodedInsn> result;
    ZydisDecoder decoder;
    ZydisDecoderInit(&decoder, ZYDIS_MACHINE_MODE_LONG_64, ZYDIS_STACK_WIDTH_64);

    size_t offset = 0;
    while (offset < buffer.size()) {
        DecodedInsn insn;
        if (!ZYAN_SUCCESS(ZydisDecoderDecodeFull(&decoder, buffer.data() + offset,
                                                 buffer.size() - offset, &insn.inst, insn.ops))) {
            offset++;
            continue;
        }
        insn.addr = start + offset;
        result.push_back(insn);
        offset += insn.inst.length;
    }
    return result;
}

auto resolve_relative_call(const DecodedInsn& insn) -> std::optional<uintptr_t> {
    if (insn.inst.mnemonic != ZYDIS_MNEMONIC_CALL ||
        insn.ops[0].type != ZYDIS_OPERAND_TYPE_IMMEDIATE || !insn.ops[0].imm.is_relative) {
        return std::nullopt;
    }

    ZyanU64 target = 0;
    if (!ZYAN_SUCCESS(ZydisCalcAbsoluteAddress(&insn.inst, &insn.ops[0], insn.addr, &target))) {
        return std::nullopt;
    }
    return static_cast<uintptr_t>(target);
}

// ---------------------------------------------------------------------------
// Step 1: find the tool vtables from their RTTI type descriptors
//
// The mangled RTTI name string (".?AVHammerTool@RBX@@") lives inside a
// TypeDescriptor, which starts 0x10 bytes before the name. MSVC emits a
// CompleteObjectLocator (COL) per class whose `type_descriptor_offset` and
// `self_offset` RVAs point back to the type descriptor / itself. The vtable
// immediately follows the COL: vtable = COL + 8.
//
// The exact tool class names can change between Roblox versions, so we look
// for the known names first and fall back to discovering *any* RTTI type
// whose name ends in "Tool@RBX".
// ---------------------------------------------------------------------------

struct ToolTypeDescriptor {
    std::string name;
    uintptr_t address = 0;
};

auto scan_section_chunked(const std::string& target, std::string_view section_name)
    -> std::vector<uintptr_t> {
    std::vector<uintptr_t> matches;
    if (target.empty()) {
        return matches;
    }

    const auto section = process::g_process.get_section(section_name);
    if (!section || section->second < target.size()) {
        return matches;
    }

    const uintptr_t section_start = section->first;
    const size_t section_size = section->second;
    constexpr size_t kChunk = 0x400000;

    for (size_t offset = 0; offset < section_size;) {
        const size_t remaining = section_size - offset;
        const size_t to_read = (std::min)(remaining, kChunk + target.size() - 1);
        const auto buffer = process::Memory::read_bytes_resilient(section_start + offset, to_read);

        if (!buffer.empty()) {
            for (size_t i = 0; i + target.size() <= buffer.size(); i++) {
                if (std::memcmp(buffer.data() + i, target.data(), target.size()) == 0) {
                    matches.push_back(section_start + offset + i);
                }
            }
        }

        offset += kChunk;
    }

    return matches;
}
auto find_type_descriptors_exact(const std::vector<std::string>& tool_names)
    -> std::unordered_map<std::string, uintptr_t> {
    std::unordered_map<std::string, uintptr_t> result;

    for (const auto& name : tool_names) {
        const std::string rtti_name = ".?AV" + name + "@RBX@@";
        auto matches = scan_section_chunked(rtti_name, ".rdata");
        if (matches.empty()) {
            matches = scan_section_chunked(rtti_name, ".data");
        }
        if (matches.empty()) {
            matches = process::Memory::scan_string(rtti_name); // whole-module fallback
        }
        if (matches.empty()) {
            spdlog::warn("Btools: RTTI name string '{}' not found", rtti_name);
            continue;
        }

        result[name] = matches.front() - 0x10;
    }

    return result;
}

// discover *any* RTTI type descriptor whose name ends in "Tool@RBX"
auto find_type_descriptors_by_suffix() -> std::vector<ToolTypeDescriptor> {
    std::vector<ToolTypeDescriptor> result;
    constexpr const char* kSuffix = "Tool@RBX@@";

    for (const auto& section_name : {std::string_view(".rdata"), std::string_view(".data")}) {
        auto suffix_matches = scan_section_chunked(kSuffix, section_name);
        if (suffix_matches.empty()) {
            suffix_matches = process::Memory::scan_string(kSuffix); // whole-module fallback
        }

        for (const auto suffix_addr : suffix_matches) {
            if (suffix_addr < 0x80) {
                continue;
            }

            const auto buffer = process::Memory::read_bytes_resilient(suffix_addr - 0x80, 0x80);
            if (buffer.empty()) {
                continue;
            }

            // walk back to the ".?AV" prefix that starts this RTTI name string
            int64_t prefix = -1;
            for (int64_t i = static_cast<int64_t>(buffer.size()) - 4; i >= 0; i--) {
                if (std::memcmp(buffer.data() + i, ".?AV", 4) == 0) {
                    prefix = i;
                    break;
                }
            }
            if (prefix < 0) {
                continue;
            }

            // name = everything between ".?AV" and the first "@@"
            const uintptr_t string_addr = suffix_addr - 0x80 + prefix;
            const auto name_buffer = process::Memory::read_bytes_resilient(string_addr + 4, 0x80);
            if (name_buffer.empty()) {
                continue;
            }

            std::string name;
            for (size_t i = 0; i + 1 < name_buffer.size(); i++) {
                if (name_buffer[i] == '@' && name_buffer[i + 1] == '@') {
                    name.assign(reinterpret_cast<const char*>(name_buffer.data()), i);
                    break;
                }
            }
            if (name.empty() || name.size() > 64 || name == "Tool@RBX" ||
                !name.ends_with("Tool@RBX")) {
                continue;
            }

            result.push_back({name, string_addr - 0x10});
        }

        if (!result.empty()) {
            break;
        }
    }

    return result;
}

// resolve each type descriptor to its class vtable (vtable = COL + 8)
auto find_vtable_for_type_descriptors(const std::vector<ToolTypeDescriptor>& type_descriptors)
    -> std::unordered_map<std::string, uintptr_t> {
    const uintptr_t imagebase = process::g_process.get_module_base();
    const uintptr_t code_end = imagebase + 0x10000000;
    constexpr size_t kColSize = sizeof(process::RttiCompleteObjectLocatorX64);

    std::unordered_map<std::string, uintptr_t> vtables;

    for (const auto& section_name : {std::string_view(".rdata"), std::string_view(".data")}) {
        const auto section = process::g_process.get_section(section_name);
        if (!section) {
            continue;
        }

        const uintptr_t section_start = section->first;
        const uintptr_t section_end = section_start + section->second;
        constexpr size_t kChunk = 0x100000;

        for (uintptr_t addr = section_start; addr < section_end;) {
            const size_t remaining = static_cast<size_t>(section_end - addr);
            const size_t to_read = (std::min)(remaining, kChunk + kColSize);
            const auto buffer = process::Memory::read_bytes_resilient(addr, to_read);

            if (!buffer.empty()) {
                for (size_t i = 0; i + kColSize <= buffer.size(); i += 4) {
                    uint32_t signature = 0;
                    int32_t td_offset = 0;
                    int32_t self_offset = 0;
                    std::memcpy(&signature, buffer.data() + i, sizeof(signature));
                    if (signature != 1) {
                        continue;
                    }
                    std::memcpy(&td_offset, buffer.data() + i + 0x0C, sizeof(td_offset));
                    std::memcpy(&self_offset, buffer.data() + i + 0x14, sizeof(self_offset));

                    const uintptr_t col_addr = addr + i;
                    if (imagebase + static_cast<int64_t>(self_offset) != col_addr) {
                        continue;
                    }

                    const uintptr_t type_descriptor = imagebase + static_cast<int64_t>(td_offset);
                    for (const auto& td : type_descriptors) {
                        if (vtables.contains(td.name) || td.address != type_descriptor) {
                            continue;
                        }

                        // validate the vtable: its first entry must point into code
                        const uintptr_t vtable = col_addr + 8;
                        const auto first_entry = process::Memory::read<uintptr_t>(vtable);
                        if (!first_entry || *first_entry < imagebase || *first_entry >= code_end) {
                            continue;
                        }

                        vtables[td.name] = vtable;
                        break;
                    }
                }
            }

            addr += kChunk;
        }

        if (vtables.size() == type_descriptors.size()) {
            break;
        }
    }

    return vtables;
}

auto find_tool_vtables() -> std::unordered_map<std::string, uintptr_t> {
    // known tool class names first
    const auto exact = find_type_descriptors_exact({"HammerTool", "GrabTool", "CloneTool"});
    if (!exact.empty()) {
        std::vector<ToolTypeDescriptor> tds;
        for (const auto& [name, addr] : exact) {
            tds.push_back({name, addr});
        }

        auto vtables = find_vtable_for_type_descriptors(tds);
        if (!vtables.empty()) {
            return vtables;
        }
    }

    // fall back to discovering any *Tool@RBX RTTI type descriptor
    auto discovered = find_type_descriptors_by_suffix();
    if (!discovered.empty()) {
        auto vtables = find_vtable_for_type_descriptors(discovered);
        if (!vtables.empty()) {
            return vtables;
        }
    }

    return {};
}

// ---------------------------------------------------------------------------
// Step 2: find the tool constructor and MouseCommandWorkspace (back-pointer)
//
// The constructor references its own vtable (lea + [this] = vtable). It also
// stores the Workspace argument (RDX at entry) back into the object at a
// small offset - that offset is MouseCommandWorkspace. We track a tiny
// register dataflow (this = RCX, workspace = RDX at entry) so copies through
// callee-saved registers are followed too.
// ---------------------------------------------------------------------------

struct ConstructorInfo {
    uintptr_t address = 0;
    size_t workspace_offset = 0;
};

// In the fallback-window case we have no reliable function start, so recover
// the true entry of the function containing `ref` (the vtable LEA) by finding
// the last `ret` before it (end of the previous function) and skipping any
// inter-function 0xCC padding. This entry is what the factory calls, which we
// need for the subsequent allocation-size xref scan.
auto function_entry_before_ref(const std::vector<DecodedInsn>& insns, uintptr_t ref)
    -> std::optional<uintptr_t> {
    uintptr_t after_ret = 0;
    for (const auto& insn : insns) {
        if (insn.addr >= ref) {
            break;
        }
        if (insn.inst.mnemonic == ZYDIS_MNEMONIC_RET) {
            after_ret = insn.addr + insn.inst.length;
        }
    }
    if (after_ret == 0) {
        return std::nullopt;
    }

    while (const auto b = process::Memory::read<uint8_t>(after_ret)) {
        if (*b != 0xCC) {
            break;
        }
        after_ret++;
    }

    return after_ret;
}

auto find_constructor(uintptr_t vtable) -> std::optional<ConstructorInfo> {
    const auto xrefs = process::g_xref.scan(vtable);
    if (xrefs.empty()) {
        spdlog::warn("Btools: no xrefs to vtable {:#x}", vtable);
        return std::nullopt;
    }

    std::optional<ConstructorInfo> fallback;

    for (const auto xref : xrefs) {
        // prefer the exact function start, but fall back to a window ending at
        // the reference so we still work when the code has no 0xCC padding
        uintptr_t scan_start = 0;
        size_t scan_size = 0;
        bool used_window = false;
        if (const auto func_start = process::helpers::find_function_start(xref)) {
            scan_start = *func_start;
            scan_size = process::helpers::estimate_function_size(*func_start, 0x1000);
        } else {
            scan_start = xref - 0x100;
            scan_size = 0x1000;
            used_window = true;
        }
        if (scan_start == 0 || scan_size < 0x40) {
            continue;
        }

        const auto insns = disassemble_range(scan_start, scan_size);
        if (insns.empty()) {
            continue;
        }

        // origin[reg] == ZYDIS_REGISTER_RCX  -> holds the `this` pointer
        // origin[reg] == ZYDIS_REGISTER_RDX  -> holds the workspace argument
        std::unordered_map<ZydisRegister, ZydisRegister> origin;
        origin[ZYDIS_REGISTER_RCX] = ZYDIS_REGISTER_RCX;
        origin[ZYDIS_REGISTER_RDX] = ZYDIS_REGISTER_RDX;

        // stack slots spilled from `this` / the workspace argument (MSVC often
        // spills them to [rsp+..] or [rbp+..] when a call would clobber a
        // caller-saved register)
        std::map<std::pair<ZydisRegister, int64_t>, ZydisRegister> spilled;

        bool has_vtable_store = false;

        for (const auto& insn : insns) {
            const auto& inst = insn.inst;
            const auto& ops = insn.ops;

            // calls clobber the caller-saved registers
            if (inst.mnemonic == ZYDIS_MNEMONIC_CALL) {
                for (const auto reg : {ZYDIS_REGISTER_RAX, ZYDIS_REGISTER_RCX, ZYDIS_REGISTER_RDX,
                                       ZYDIS_REGISTER_R8, ZYDIS_REGISTER_R9, ZYDIS_REGISTER_R10,
                                       ZYDIS_REGISTER_R11}) {
                    origin[reg] = ZYDIS_REGISTER_NONE;
                }
                continue;
            }

            // a ret marks the end of the previous function (matters for window scans)
            if (inst.mnemonic == ZYDIS_MNEMONIC_RET) {
                origin[ZYDIS_REGISTER_RCX] = ZYDIS_REGISTER_RCX;
                origin[ZYDIS_REGISTER_RDX] = ZYDIS_REGISTER_RDX;
                spilled.clear();
                has_vtable_store = false;
                continue;
            }

            if (inst.mnemonic == ZYDIS_MNEMONIC_MOV || inst.mnemonic == ZYDIS_MNEMONIC_LEA) {
                if (ops[0].type == ZYDIS_OPERAND_TYPE_REGISTER) {
                    // register definition
                    ZydisRegister src_origin = ZYDIS_REGISTER_NONE;
                    if (inst.mnemonic == ZYDIS_MNEMONIC_MOV &&
                        ops[1].type == ZYDIS_OPERAND_TYPE_REGISTER) {
                        src_origin = origin[ops[1].reg.value];
                    } else if (inst.mnemonic == ZYDIS_MNEMONIC_MOV &&
                               ops[1].type == ZYDIS_OPERAND_TYPE_MEMORY) {
                        const auto& mem = ops[1].mem;
                        if (mem.base == ZYDIS_REGISTER_RSP || mem.base == ZYDIS_REGISTER_RBP) {
                            // reload from a previously spilled stack slot
                            const auto it = spilled.find({mem.base, mem.disp.value});
                            if (it != spilled.end()) {
                                src_origin = it->second;
                            }
                        }
                    } else if (inst.mnemonic == ZYDIS_MNEMONIC_LEA &&
                               ops[1].type == ZYDIS_OPERAND_TYPE_MEMORY) {
                        const auto& mem = ops[1].mem;
                        if (mem.base != ZYDIS_REGISTER_NONE && mem.base != ZYDIS_REGISTER_RIP) {
                            src_origin = origin[mem.base];
                        } else if (mem.index != ZYDIS_REGISTER_NONE) {
                            src_origin = origin[mem.index];
                        }
                    }
                    origin[ops[0].reg.value] = src_origin;
                    continue;
                }

                if (ops[0].type == ZYDIS_OPERAND_TYPE_MEMORY &&
                    ops[1].type == ZYDIS_OPERAND_TYPE_REGISTER) {
                    const auto& mem = ops[0].mem;
                    if (mem.base == ZYDIS_REGISTER_RSP || mem.base == ZYDIS_REGISTER_RBP) {
                        spilled[{mem.base, mem.disp.value}] = origin[ops[1].reg.value];
                        continue;
                    }
                    if (mem.base == ZYDIS_REGISTER_NONE || mem.index != ZYDIS_REGISTER_NONE) {
                        continue;
                    }

                    if (origin[mem.base] == ZYDIS_REGISTER_RCX) {
                        // vtable store: [this + 0] = <vtable reg>
                        if (!mem.disp.has_displacement) {
                            has_vtable_store = true;
                            continue;
                        }

                        // workspace back-pointer: [this + disp] = <workspace reg>
                        if (origin[ops[1].reg.value] == ZYDIS_REGISTER_RDX) {
                            const int64_t disp = mem.disp.value;
                            if (disp >= 0x10 && disp <= 0x1000 && disp % 8 == 0) {
                                uintptr_t entry_addr = scan_start;
                                if (used_window) {
                                    if (const auto e = function_entry_before_ref(insns, xref)) {
                                        entry_addr = *e;
                                    }
                                }
                                ConstructorInfo candidate{entry_addr,
                                                          static_cast<size_t>(disp)};
                                if (has_vtable_store) {
                                    return candidate;
                                }
                                if (!fallback) {
                                    fallback = candidate;
                                }
                            }
                        }
                    }
                }
                continue;
            }

            // any other instruction defining a register kills its origin
            if (ops[0].type == ZYDIS_OPERAND_TYPE_REGISTER) {
                origin[ops[0].reg.value] = ZYDIS_REGISTER_NONE;
            }
        }
    }

    if (!fallback) {
        spdlog::warn("Btools: constructor analysis for vtable {:#x} examined {} xref(s) but "
                     "found no workspace-store/constructor match",
                     vtable, xrefs.size());
    }

    return fallback;
}
// ---------------------------------------------------------------------------
// Step 2b: find the factory allocation size (ToolAllocationSize)
//
// The constructor is called by a small factory that first allocates the
// object: `mov <arg>, imm; call <allocator>; ...; call <ctor>`. The immediate
// loaded into an argument register right before a call is the allocation
// size. We take the largest aligned value across all three tools.
// ---------------------------------------------------------------------------

auto is_first_arg_register(ZydisRegister reg) -> bool {
    switch (reg) {
        case ZYDIS_REGISTER_ECX:
        case ZYDIS_REGISTER_RCX:
        case ZYDIS_REGISTER_EDX:
        case ZYDIS_REGISTER_RDX:
        case ZYDIS_REGISTER_R8D:
        case ZYDIS_REGISTER_R8:
        case ZYDIS_REGISTER_R9D:
        case ZYDIS_REGISTER_R9:
            return true;
        default:
            return false;
    }
}

// scan a code range for `mov <arg>, imm; ...; call` allocation-size patterns
auto collect_allocation_sizes(uintptr_t addr, size_t size) -> size_t {
    if (size < 0x40) {
        return 0;
    }

    const auto insns = disassemble_range(addr, size);
    if (insns.empty()) {
        return 0;
    }

    size_t best = 0;
    for (size_t i = 0; i < insns.size(); i++) {
        const auto& insn = insns[i];
        if (insn.inst.mnemonic != ZYDIS_MNEMONIC_MOV) {
            continue;
        }
        if (insn.ops[0].type != ZYDIS_OPERAND_TYPE_REGISTER ||
            insn.ops[1].type != ZYDIS_OPERAND_TYPE_IMMEDIATE) {
            continue;
        }
        if (!is_first_arg_register(insn.ops[0].reg.value)) {
            continue;
        }

        const uint64_t imm = insn.ops[1].imm.value.u;
        if (imm < 0x40 || imm > 0x1000 || imm % 8 != 0) {
            continue;
        }

        // the size must be consumed by a call shortly after
        for (size_t j = i + 1; j < (std::min)(insns.size(), i + 32); j++) {
            if (insns[j].inst.mnemonic == ZYDIS_MNEMONIC_CALL) {
                best = (std::max)(best, static_cast<size_t>(imm));
                break;
            }
        }
    }

    return best;
}

// start scanning at a code reference; prefer the exact function start but fall
// back to a window before the reference (code without 0xCC padding)
auto alloc_scan_start(uintptr_t ref) -> std::pair<uintptr_t, size_t> {
    if (const auto func_start = process::helpers::find_function_start(ref)) {
        return {*func_start, process::helpers::estimate_function_size(*func_start, 0x1000)};
    }
    return {ref - 0x100, 0x1000};
}

// find the factory allocation size from a constructor by scanning its callers
auto find_allocation_size(uintptr_t ctor_addr) -> std::optional<size_t> {
    size_t best = 0;
    const auto xrefs = process::g_xref.scan(ctor_addr);

    for (const auto xref : xrefs) {
        const auto [start, size] = alloc_scan_start(xref);
        best = (std::max)(best, collect_allocation_sizes(start, size));
    }

    return best ? std::optional<size_t>(best) : std::nullopt;
}


// ---------------------------------------------------------------------------
// Step 3: Workspace command offsets (static analysis)
//
// The `currentCommand` FLog string is referenced by Workspace::Process. That
// function starts with a null-check of the current command
// (`cmp/test [reg+disp], reg/0`). It calls ChangeMouseCommand, which installs
// the command shared_ptr pairs with four consecutive qword stores at
// d, d+8, d+0x10, d+0x18 -> current ptr, current ctrl, sticky ptr, sticky
// ctrl. We require the first store to match the null-check offset.
// ---------------------------------------------------------------------------

struct WorkspaceCommands {
    size_t current_command = 0;
    size_t current_refcount = 0;
    size_t sticky_command = 0;
    size_t sticky_refcount = 0;
};

auto find_four_command_stores(uintptr_t fn_addr) -> std::optional<WorkspaceCommands> {
    const size_t fn_size = process::helpers::estimate_function_size(fn_addr, 0x4000);
    if (fn_size < 0x40) {
        return std::nullopt;
    }

    const auto insns = disassemble_range(fn_addr, fn_size);
    if (insns.empty()) {
        return std::nullopt;
    }

    std::unordered_map<ZydisRegister, std::vector<int64_t>> disps_by_base;
    for (const auto& insn : insns) {
        if (insn.inst.mnemonic != ZYDIS_MNEMONIC_MOV) {
            continue;
        }
        if (insn.ops[0].type != ZYDIS_OPERAND_TYPE_MEMORY ||
            insn.ops[1].type != ZYDIS_OPERAND_TYPE_REGISTER) {
            continue;
        }

        const auto& mem = insn.ops[0].mem;
        if (mem.base == ZYDIS_REGISTER_NONE || !mem.disp.has_displacement) {
            continue;
        }

        const int64_t disp = mem.disp.value;
        if (disp < 0x100 || disp > 0x100000) {
            continue;
        }

        disps_by_base[mem.base].push_back(disp);
    }

    for (auto& [base, disps] : disps_by_base) {
        std::sort(disps.begin(), disps.end());
        disps.erase(std::unique(disps.begin(), disps.end()), disps.end());

        for (size_t i = 0; i + 3 < disps.size(); i++) {
            if (disps[i + 1] == disps[i] + 8 && disps[i + 2] == disps[i] + 0x10 &&
                disps[i + 3] == disps[i] + 0x18) {
                return WorkspaceCommands{static_cast<size_t>(disps[i]),
                                         static_cast<size_t>(disps[i] + 8),
                                         static_cast<size_t>(disps[i] + 0x10),
                                         static_cast<size_t>(disps[i] + 0x18)};
            }
        }
    }

    return std::nullopt;
}

auto find_current_command_check(uintptr_t fn_addr) -> std::optional<int64_t> {
    const auto insns = disassemble_range(fn_addr, 0x300);
    for (const auto& insn : insns) {
        if (insn.inst.mnemonic != ZYDIS_MNEMONIC_CMP &&
            insn.inst.mnemonic != ZYDIS_MNEMONIC_TEST) {
            continue;
        }
        if (insn.ops[0].type != ZYDIS_OPERAND_TYPE_MEMORY) {
            continue;
        }

        const auto& mem = insn.ops[0].mem;
        if (mem.base == ZYDIS_REGISTER_NONE || !mem.disp.has_displacement) {
            continue;
        }

        const int64_t disp = mem.disp.value;
        if (disp < 0x100 || disp > 0x100000) {
            continue;
        }

        const bool compares_to_zero =
            (insn.ops[1].type == ZYDIS_OPERAND_TYPE_IMMEDIATE && insn.ops[1].imm.value.u == 0) ||
            insn.ops[1].type == ZYDIS_OPERAND_TYPE_REGISTER;
        if (compares_to_zero) {
            return disp;
        }
    }
    return std::nullopt;
}

auto scan_process_candidates(uintptr_t str_addr) -> std::optional<WorkspaceCommands> {
    const auto xrefs = process::g_xref.scan(str_addr);
    for (const auto xref : xrefs) {
        const auto process_fn = process::helpers::find_function_start(xref);
        if (!process_fn) {
            continue;
        }

        const auto current_check = find_current_command_check(*process_fn);
        if (!current_check) {
            continue;
        }

        const size_t fn_size = process::helpers::estimate_function_size(*process_fn, 0x8000);
        if (fn_size < 0x40) {
            continue;
        }

        const auto insns = disassemble_range(*process_fn, fn_size);
        for (const auto& insn : insns) {
            const auto target = resolve_relative_call(insn);
            if (!target) {
                continue;
            }

            auto cmds = find_four_command_stores(*target);
            if (!cmds) {
                continue;
            }

            // the command slot written by ChangeMouseCommand must match the
            // null-check offset seen in Workspace::Process
            if (cmds->current_command == static_cast<size_t>(*current_check)) {
                return cmds;
            }
        }
    }

    return std::nullopt;
}

auto find_workspace_commands_static() -> std::optional<WorkspaceCommands> {
    const auto strings = process::Memory::scan_string("currentCommand", ".rdata");
    if (strings.empty()) {
        return std::nullopt;
    }

    // pass 1: prefer the FLog::ChangeMouseCommand string used by Workspace::Process
    for (const auto str_addr : strings) {
        const auto window = process::Memory::read_bytes(str_addr - 0x80, 0x80 + 512);
        const std::string blob(window.begin(), window.end());
        if (blob.find("ChangeMouseCommand") == std::string::npos) {
            continue;
        }
        if (auto cmds = scan_process_candidates(str_addr)) {
            return cmds;
        }
    }

    // pass 2: fall back to any string containing "currentCommand"
    for (const auto str_addr : strings) {
        if (auto cmds = scan_process_candidates(str_addr)) {
            return cmds;
        }
    }

    return std::nullopt;
}

// ---------------------------------------------------------------------------
// Step 4: dynamic cross-validation from a live tool object (if one is equipped)
// ---------------------------------------------------------------------------

auto is_tool_object(uintptr_t address) -> bool {
    const auto rtti = process::Rtti::scan_rtti(address);
    if (!rtti) {
        return false;
    }
    // Match HammerTool/GrabTool/CloneTool/... but not the Instance `Tool` class
    return rtti->name != "Tool@RBX" && rtti->name.ends_with("Tool@RBX");
}

auto find_workspace_commands_dynamic(uintptr_t workspace_addr)
    -> std::optional<WorkspaceCommands> {
    std::vector<size_t> tool_slots;
    for (size_t offset = 0; offset < 0x1000; offset += 0x8) {
        const auto ptr = process::Memory::read<uintptr_t>(workspace_addr + offset);
        if (!ptr || *ptr < 0x10000) {
            continue;
        }
        if (is_tool_object(*ptr)) {
            tool_slots.push_back(offset);
        }
    }

    // currentCommand and stickyCommand are two shared_ptr slots, 0x10 apart
    for (const auto slot : tool_slots) {
        const auto it = std::find(tool_slots.begin(), tool_slots.end(), slot + 0x10);
        if (it != tool_slots.end()) {
            return WorkspaceCommands{slot, slot + 0x8, slot + 0x10, slot + 0x18};
        }
    }
    return std::nullopt;
}

auto find_tool_vtable_dynamic(uintptr_t workspace_addr)
    -> std::optional<std::pair<std::string, uintptr_t>> {
    for (size_t offset = 0; offset < 0x1000; offset += 0x8) {
        const auto ptr = process::Memory::read<uintptr_t>(workspace_addr + offset);
        if (!ptr || *ptr < 0x10000) {
            continue;
        }
        if (!is_tool_object(*ptr)) {
            continue;
        }

        const auto rtti = process::Rtti::scan_rtti(*ptr);
        const auto vtable = process::Memory::read<uintptr_t>(*ptr);
        if (rtti && vtable) {
            return std::make_pair(rtti->name, *vtable);
        }
    }

    return std::nullopt;
}

} // namespace

auto dump() -> bool {
    auto vtables = find_tool_vtables();

    // if the static RTTI scan failed, fall back to a live tool object (if equipped)
    if (vtables.empty() && dumper::g_workspace && dumper::g_workspace->is_valid()) {
        if (const auto dyn = find_tool_vtable_dynamic(dumper::g_workspace->get_address())) {
            spdlog::info("Btools: discovered {} vtable from a live tool object", dyn->first);
            vtables[dyn->first] = dyn->second;
        }
    }

    if (vtables.empty()) {
        spdlog::error("Btools: failed to find any tool vtables");
        return false;
    }
    spdlog::info("Btools: found {} tool vtable(s)", vtables.size());

    // --- MouseCommandWorkspace + constructors ---
    std::optional<size_t> workspace_offset_static;
    std::vector<uintptr_t> constructors;
    for (const auto& [name, vtable] : vtables) {
        const auto ctor = find_constructor(vtable);
        if (!ctor) {
            spdlog::warn("Btools: could not locate {} constructor", name);
            continue;
        }
        constructors.push_back(ctor->address);
        spdlog::info("Btools: {} constructor at {:#x}, workspace offset {:#x}", name,
                     ctor->address, ctor->workspace_offset);
        if (!workspace_offset_static) {
            workspace_offset_static = ctor->workspace_offset;
        }
    }

    // --- ToolAllocationSize (largest tool allocation) ---
    size_t alloc_size = 0;
    for (const auto ctor : constructors) {
        if (const auto size = find_allocation_size(ctor)) {
            alloc_size = (std::max)(alloc_size, *size);
        }
    }

    // --- Workspace command offsets (static analysis) ---
    auto commands = find_workspace_commands_static();

    // --- dynamic cross-validation (if a tool is currently equipped) ---
    std::optional<size_t> workspace_offset = workspace_offset_static;
    if (dumper::g_workspace && dumper::g_workspace->is_valid()) {
        const uintptr_t workspace_addr = dumper::g_workspace->get_address();

        if (const auto dyn_commands = find_workspace_commands_dynamic(workspace_addr)) {
            if (commands && commands->current_command != dyn_commands->current_command) {
                spdlog::warn(
                    "Btools: static Workspace command offset ({:#x}) disagrees with live "
                    "object ({:#x}); using live value",
                    commands->current_command, dyn_commands->current_command);
            }
            commands = dyn_commands;
        }

        // workspace back-pointer from a live tool object
        const auto tool = [&]() -> std::optional<uintptr_t> {
            for (size_t offset = 0; offset < 0x1000; offset += 0x8) {
                const auto ptr = process::Memory::read<uintptr_t>(workspace_addr + offset);
                if (!ptr || *ptr < 0x10000) {
                    continue;
                }
                if (is_tool_object(*ptr)) {
                    return *ptr;
                }
            }
            return std::nullopt;
        }();

        if (tool) {
            if (const auto backptr =
                    process::helpers::find_pointer_offset(*tool, workspace_addr, 0x300)) {
                if (workspace_offset && *workspace_offset != *backptr) {
                    spdlog::warn(
                        "Btools: static MouseCommand::Workspace ({:#x}) disagrees with live "
                        "object ({:#x}); using live value",
                        *workspace_offset, *backptr);
                }
                workspace_offset = *backptr;
            }
        }
    }

    if (!workspace_offset) {
        spdlog::error("Btools: failed to find MouseCommandWorkspace offset");
        return false;
    }
    if (!commands) {
        spdlog::error("Btools: failed to find Workspace command offsets");
        return false;
    }
    if (alloc_size == 0) {
        spdlog::error("Btools: failed to find ToolAllocationSize");
        return false;
    }

    g_dumper.add_offset("Btools", "WorkspaceCurrentCommand", commands->current_command,
                        "shared_ptr<MouseCommand>::ptr - active build tool", FieldType::Pointer);
    g_dumper.add_offset("Btools", "WorkspaceCurrentRefCount", commands->current_refcount,
                        "shared_ptr<MouseCommand> control block", FieldType::Pointer);
    g_dumper.add_offset("Btools", "WorkspaceStickyCommand", commands->sticky_command,
                        "shared_ptr<MouseCommand>::ptr - persists across interactions",
                        FieldType::Pointer);
    g_dumper.add_offset("Btools", "WorkspaceStickyRefCount", commands->sticky_refcount,
                        "shared_ptr<MouseCommand> control block", FieldType::Pointer);
    g_dumper.add_offset("Btools", "MouseCommandWorkspace", *workspace_offset,
                        "back-pointer to the owning Workspace", FieldType::Pointer);
    g_dumper.add_offset("Btools", "ToolAllocationSize", alloc_size,
                        "largest tool (GrabTool) allocation size for a fake tool buffer",
                        FieldType::UInt32);

    return true;
}

} // namespace dumper::stages::btools

REGISTER_STAGE(btools)