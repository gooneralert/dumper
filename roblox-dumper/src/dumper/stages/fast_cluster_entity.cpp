#include "dumper/dumper.h"
#include "dumper/stages/registry.h"
#include "process/memory/memory.h"
#include "process/process.h"
#include "process/rtti/rtti.h"
#include <algorithm>
#include <array>
#include <cstring>
#include <optional>
#include <spdlog/spdlog.h>
#include <string>
#include <unordered_set>
#include <vector>

namespace dumper::stages::fast_cluster_entity {

namespace {

constexpr const char* kRttiPrefix = ".?AVFastClusterEntity@";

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

// locate the RTTI TypeDescriptor(s) for FastClusterEntity. The class lives in
// the RBX namespace (".?AVFastClusterEntity@RBX@@"), so we match the prefix
// and require a complete, null-terminated RTTI name ending in "@@".
auto find_type_descriptors() -> std::vector<uintptr_t> {
    auto matches = scan_section_chunked(kRttiPrefix, ".rdata");
    if (matches.empty()) {
        matches = scan_section_chunked(kRttiPrefix, ".data");
    }
    if (matches.empty()) {
        matches = process::Memory::scan_string(kRttiPrefix); // whole-module fallback
    }

    std::vector<uintptr_t> descriptors;
    std::unordered_set<uintptr_t> seen;

    for (const auto pos : matches) {
        if (pos < 0x10) {
            continue;
        }

        // confirm it is a complete RTTI name string ending in "@@"
        const auto name = process::Memory::read_string(pos, 256);
        if (!name || name->size() < std::string(kRttiPrefix).size() + 2) {
            continue;
        }
        if (!name->ends_with("@@")) {
            continue;
        }

        const uintptr_t descriptor = pos - 0x10;
        if (seen.insert(descriptor).second) {
            descriptors.push_back(descriptor);
        }
    }

    return descriptors;
}

// resolve a type descriptor to its class vtable, replicating the logic of the
// working fastcluster_dumper.py:
//   1. the CompleteObjectLocator is found by locating the type-descriptor RVA
//      (DWORD) inside .rdata and validating the COL's signature/class fields
//   2. the vtable is found by locating the COL address (QWORD) inside .rdata
//      and validating its first entry points into code.
// NOTE: unlike btools we deliberately do NOT validate the COL `self` field -
// some builds leave it zero/patched, and the python dumper works without it.
auto find_vtable_rva(uintptr_t type_descriptor) -> std::optional<uintptr_t> {
    const uintptr_t imagebase = process::g_process.get_module_base();
    const uintptr_t code_end = imagebase + 0x10000000;
    constexpr size_t kColSize = sizeof(process::RttiCompleteObjectLocatorX64);

    const auto in_code = [&](uintptr_t ptr) { return ptr >= imagebase && ptr < code_end; };

    // --- 1. find CompleteObjectLocator(s) referencing the type descriptor ---
    const uint32_t td_rva = static_cast<uint32_t>(type_descriptor - imagebase);
    std::array<uint8_t, 4> td_key{};
    std::memcpy(td_key.data(), &td_rva, sizeof(td_rva));

    std::vector<uintptr_t> locators;
    for (const auto& section_name : {std::string_view(".rdata"), std::string_view(".data")}) {
        const auto section = process::g_process.get_section(section_name);
        if (!section) {
            continue;
        }

        const uintptr_t section_start = section->first;
        const size_t section_size = section->second;
        constexpr size_t kChunk = 0x400000;

        for (size_t offset = 0; offset < section_size;) {
            const size_t remaining = section_size - offset;
            const size_t to_read = (std::min)(remaining, kChunk + 3);
            const auto buffer = process::Memory::read_bytes(section_start + offset, to_read);

            if (!buffer.empty()) {
                for (size_t i = 0; i + 4 <= buffer.size(); i++) {
                    if (std::memcmp(buffer.data() + i, td_key.data(), 4) != 0) {
                        continue;
                    }

                    const uintptr_t col_addr = section_start + offset + i - 0x0C;
                    if (col_addr < imagebase) {
                        continue;
                    }

                    const auto col = process::Memory::read_bytes_resilient(col_addr, kColSize);
                    if (col.empty()) {
                        continue;
                    }

                    uint32_t signature = 0;
                    uint32_t class_descriptor_offset = 0;
                    std::memcpy(&signature, col.data() + 0x00, sizeof(signature));
                    std::memcpy(&class_descriptor_offset, col.data() + 0x10,
                                sizeof(class_descriptor_offset));
                    if (signature > 1) {
                        continue;
                    }
                    if (class_descriptor_offset == 0 ||
                        class_descriptor_offset >= 0x10000000) {
                        continue;
                    }

                    locators.push_back(col_addr);
                }
            }

            offset += kChunk;
        }

        if (!locators.empty()) {
            break;
        }
    }

    // --- 2. find the vtable(s) referencing a locator ---
    for (const auto locator : locators) {
        const uint64_t locator_value = locator;
        std::array<uint8_t, 8> loc_key{};
        std::memcpy(loc_key.data(), &locator_value, sizeof(locator_value));

        const uintptr_t locator_off = locator - imagebase;

        for (const auto& section_name : {std::string_view(".rdata"), std::string_view(".data")}) {
            const auto section = process::g_process.get_section(section_name);
            if (!section) {
                continue;
            }

            const uintptr_t section_start = section->first;
            const size_t section_size = section->second;
            constexpr size_t kChunk = 0x400000;

            for (size_t offset = 0; offset < section_size;) {
                const size_t remaining = section_size - offset;
                const size_t to_read = (std::min)(remaining, kChunk + 7);
                const auto buffer = process::Memory::read_bytes_resilient(section_start + offset, to_read);

                if (!buffer.empty()) {
                    for (size_t i = 0; i + 8 <= buffer.size(); i++) {
                        if (std::memcmp(buffer.data() + i, loc_key.data(), 8) != 0) {
                            continue;
                        }

                        const uintptr_t pos_off = (section_start + offset + i) - imagebase;
                        // skip matches that fall inside the locator itself
                        if (pos_off >= locator_off && pos_off < locator_off + 0x20) {
                            continue;
                        }

                        const uintptr_t vtable = section_start + offset + i + 8;
                        if (vtable + 8 > section_start + section_size) {
                            continue;
                        }

                        const auto first_entry = process::Memory::read<uintptr_t>(vtable);
                        if (!first_entry || !in_code(*first_entry)) {
                            continue;
                        }

                        return vtable - imagebase;
                    }
                }

                offset += kChunk;
            }
        }
    }

    return std::nullopt;
}

} // namespace

auto dump() -> bool {
    const auto descriptors = find_type_descriptors();
    if (descriptors.empty()) {
        spdlog::error("FastClusterEntity: RTTI type descriptor not found");
        return false;
    }

    std::optional<uintptr_t> vtable_rva;
    for (const auto descriptor : descriptors) {
        vtable_rva = find_vtable_rva(descriptor);
        if (vtable_rva) {
            break;
        }
    }

    if (!vtable_rva) {
        spdlog::error("FastClusterEntity: failed to find vtable via RTTI");
        return false;
    }

    spdlog::info("FastClusterEntity: VTableRva = {:#x}", *vtable_rva);

    // --- engine chams offsets (stable layout, mirrors fastcluster_dumper.py) ---
    g_dumper.add_offset("FastClusterEntity", "VTableRva", *vtable_rva,
                        "RVA of the FastClusterEntity vtable (engine chams)",
                        FieldType::Pointer);
    g_dumper.add_offset("FastClusterEntity", "ContextPtr", 0x08, "", FieldType::Pointer);
    g_dumper.add_offset("FastClusterEntity", "RenderQueueId", 0x10, "", FieldType::UInt32);
    g_dumper.add_offset("FastClusterEntity", "AlphaByte", 0x14, "", FieldType::UInt8);
    g_dumper.add_offset("FastClusterEntity", "MaterialPtr", 0x20, "", FieldType::Pointer);
    g_dumper.add_offset("FastClusterEntity", "DecalMaterialPtr", 0x48, "", FieldType::Pointer);
    g_dumper.add_offset("FastClusterEntity", "TechniqueArrayPtr", 0x70, "",
                        FieldType::Pointer);
    g_dumper.add_offset("FastClusterEntity", "PrimitiveIndexArrayPtr", 0x80, "",
                        FieldType::Pointer);
    g_dumper.add_offset("FastClusterEntity", "BBoxMinX", 0x98, "", FieldType::Float);
    g_dumper.add_offset("FastClusterEntity", "BBoxMinY", 0x9C, "", FieldType::Float);
    g_dumper.add_offset("FastClusterEntity", "BBoxMinZ", 0xA0, "", FieldType::Float);
    g_dumper.add_offset("FastClusterEntity", "BBoxMaxX", 0xA4, "", FieldType::Float);
    g_dumper.add_offset("FastClusterEntity", "BBoxMaxY", 0xA8, "", FieldType::Float);
    g_dumper.add_offset("FastClusterEntity", "BBoxMaxZ", 0xAC, "", FieldType::Float);
    g_dumper.add_offset("FastClusterEntity", "RenderQueueAlwaysOnTop", 13, "",
                        FieldType::UInt32);

    g_dumper.add_offset("TechniqueArray", "BeginOffset", 0x00, "", FieldType::Pointer);
    g_dumper.add_offset("TechniqueArray", "EndOffset", 0x08, "", FieldType::Pointer);
    g_dumper.add_offset("TechniqueArray", "EntryStride", 136, "", FieldType::UInt32);

    g_dumper.add_offset("MaterialLayer", "Stride", 136, "", FieldType::UInt32);
    g_dumper.add_offset("MaterialLayer", "FillModeByte", 0x11, "", FieldType::UInt8);
    g_dumper.add_offset("MaterialLayer", "MatFlags", 0x18, "", FieldType::UInt32);
    g_dumper.add_offset("MaterialLayer", "Param", 0x1C, "", FieldType::UInt32);
    g_dumper.add_offset("MaterialLayer", "Flags2", 0x20, "", FieldType::UInt32);
    g_dumper.add_offset("MaterialLayer", "ColorData", 0x24, "", FieldType::UInt32);

    return true;
}

} // namespace dumper::stages::fast_cluster_entity

REGISTER_STAGE(fast_cluster_entity)

