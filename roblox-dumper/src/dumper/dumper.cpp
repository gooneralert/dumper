#include "dumper.h"
#include "bridge/bridge.h"
#include "process/memory/memory.h"
#include "stages/data_model/data_model.h"
#include "stages/instance/instance.h"
#include "stages/player/player.h"
#include "stages/property_descriptors/property_descriptors.h"
#include "stages/registry.h"
#include "stages/value/value.h"
#include "stages/visual_engine/visual_engine.h"
#include "stages/workspace/workspace.h"
#include <cstring>
#include <fstream>
#include <spdlog/spdlog.h>
#include <thread>
#include <vector>

namespace dumper {

    Dumper::~Dumper() {}

    auto Dumper::start() -> bool {
        spdlog::info("Dumper starting.\n");

        if (!stages::visual_engine::dump()) {
            spdlog::error("Failed to dump VisualEngine");
            return false;
        }

        if (!stages::data_model::dump_ptr()) {
            spdlog::error("Failed to find DataModel pointer");
            return false;
        }

        if (!stages::instance::dump()) {
            spdlog::error("Failed to dump Instance");
            return false;
        }

        g_data_model = roblox::Instance(g_data_model_addr);

        if (!stages::value::dump()) {
            spdlog::error("Failed to dump Value offset");
            return false;
        }

        if (!bridge::g_bridge.initialize()) {
            spdlog::error("Failed to initialize bridge");
            return false;
        }

        if (!stages::data_model::dump()) {
            spdlog::error("Failed to dump DataModel");
            return false;
        }

        if (!stages::player::dump()) {
            spdlog::error("Failed to dump Player");
        }

        stages::workspace::dump();

        g_data_model = roblox::Instance(g_data_model_addr);
        g_lighting = g_data_model.find_first_child_of_class("Lighting");
        g_workspace = g_data_model.find_first_child_of_class("Workspace");

        if (!stages::property_descriptors::dump()) {
            spdlog::error("Failed to dump PropertyDescriptors");
        }

        std::vector<std::thread> threads;
        for (const auto& stage : stages::g_stage_registry) {
            threads.emplace_back([&stage]() {
                if (!stage.dump()) {
                    spdlog::error("Failed to dump {}", stage.name);
                }
            });
        }

        for (auto& thread : threads) {
            thread.join();
        }

        return true;
    }

    auto Dumper::add_offset(const std::string& namespace_name, const std::string& offset_name,
                            size_t offset, const std::string& comment, FieldType type) -> void {
        std::lock_guard<std::mutex> lock(m_offset_mutex);
        m_offsets[namespace_name].push_back({offset_name, offset, comment, type});
        spdlog::info("Added offset: {}::{} = 0x{:X}", namespace_name, offset_name, offset);
    }

    auto Dumper::add_enum(const std::string& enum_name, const std::string& entry_name, int value)
        -> void {
        std::lock_guard<std::mutex> lock(m_offset_mutex);
        m_enums[enum_name].push_back({entry_name, value});
    }

    auto Dumper::set_namespace_comment(const std::string& namespace_name,
                                       const std::string& comment) -> void {
        std::lock_guard<std::mutex> lock(m_offset_mutex);
        m_namespace_comments[namespace_name] = comment;
    }

    auto Dumper::get_offset(const std::string& namespace_name, const std::string& offset_name) const
        -> std::optional<size_t> {
        std::lock_guard<std::mutex> lock(m_offset_mutex);
        auto it = m_offsets.find(namespace_name);
        if (it == m_offsets.end()) {
            return std::nullopt;
        }

        for (const auto& entry : it->second) {
            if (entry.name == offset_name) {
                return entry.offset;
            }
        }

        return std::nullopt;
    }

} // namespace dumper
