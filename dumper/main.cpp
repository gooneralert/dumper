#include "code/scan-calls/scan_calls.h"
#include "code/scan-lea-refs/scan_lea_refs.h"
#include "core/add-offset/add_offset.h"
#include "image/load-image/load_image.h"
#include "image/sync-page-cache/sync_page_cache.h"
#include "instance/derive-instance-layout/derive_instance_layout.h"
#include "instance/index-instances/index_instances.h"
#include "layout/probe-string/probe_string.h"
#include "output/write-header/write_header.h"
#include "output/write-warmup/write_warmup.h"
#include "process/attach/attach.h"
#include "process/query-version/query_version.h"
#include "reflect/derive-accessor-layout/derive_accessor_layout.h"
#include "reflect/derive-class-layout/derive_class_layout.h"
#include "reflect/derive-func-layout/derive_func_layout.h"
#include "reflect/derive-member-layout/derive_member_layout.h"
#include "reflect/index-props/index_props.h"
#include "reflect/scan-class-descriptors/scan_class_descriptors.h"
#include "reflect/scan-members/scan_members.h"
#include "resolve/resolve-aliases/resolve_aliases.h"
#include "resolve/resolve-walk-speed-check/resolve_walk_speed_check.h"
#include "resolve/resolve-anchored/resolve_anchored.h"
#include "resolve/resolve-alloc/resolve_alloc.h"
#include "resolve/resolve-chams/resolve_chams.h"
#include "resolve/resolve-cluster/resolve_cluster.h"
#include "resolve/resolve-part-cluster-update/resolve_part_cluster_update.h"
#include "resolve/resolve-data-model-strings/resolve_data_model_strings.h"
#include "resolve/resolve-entity-draw/resolve_entity_draw.h"
#include "resolve/resolve-flags/resolve_flags.h"
#include "resolve/resolve-gfx/resolve_gfx.h"
#include "resolve/resolve-binding-owner/resolve_binding_owner.h"
#include "resolve/resolve-bound-funcs/resolve_bound_funcs.h"
#include "resolve/resolve-lighting/resolve_lighting.h"
#include "resolve/resolve-cframe/resolve_cframe.h"
#include "resolve/resolve-chains/resolve_chains.h"
#include "resolve/resolve-com-slots/resolve_com_slots.h"
#include "resolve/resolve-content/resolve_content.h"
#include "resolve/resolve-creator-table/resolve_creator_table.h"
#include "resolve/resolve-data-model/resolve_data_model.h"
#include "resolve/resolve-default-arena/resolve_default_arena.h"
#include "resolve/resolve-dummynode/resolve_dummynode.h"
#include "resolve/resolve-fflag/resolve_fflag.h"
#include "resolve/resolve-health/resolve_health.h"
#include "resolve/resolve-humanoid-state/resolve_humanoid_state.h"
#include "resolve/resolve-humanoid/resolve_humanoid.h"
#include "resolve/resolve-instance-new/resolve_instance_new.h"
#include "resolve/resolve-instances/resolve_instances.h"
#include "resolve/resolve-primitive-pv/resolve_primitive_pv.h"
#include "resolve/resolve-luau-page/resolve_luau_page.h"
#include "resolve/resolve-luau-gc/resolve_luau_gc.h"
#include "resolve/resolve-player-user-id/resolve_player_user_id.h"
#include "resolve/resolve-primitive-link/resolve_primitive_link.h"
#include "resolve/resolve-primitive-version/resolve_primitive_version.h"
#include "resolve/resolve-props/resolve_props.h"
#include "resolve/resolve-raycast/resolve_raycast.h"
#include "resolve/resolve-render-job/resolve_render_job.h"
#include "resolve/resolve-to-render-view/resolve_to_render_view.h"
#include "resolve/resolve-set-parent/resolve_set_parent.h"
#include "resolve/resolve-sky/resolve_sky.h"
#include "resolve/resolve-singletons/resolve_singletons.h"
#include "resolve/resolve-task-scheduler/resolve_task_scheduler.h"
#include "resolve/resolve-touch-push/resolve_touch_push.h"
#include "resolve/resolve-touch-send/resolve_touch_send.h"
#include "resolve/resolve-variant/resolve_variant.h"
#include "resolve/resolve-value/resolve_value.h"
#include "resolve/resolve-vbptr/resolve_vbptr.h"
#include "resolve/resolve-viewport/resolve_viewport.h"
#include "resolve/resolve-world/resolve_world.h"
#include "resolve/resolve-visual-engine/resolve_visual_engine.h"
#include "resolve/resolve-vtables/resolve_vtables.h"
#include "rtti/scan-locators/scan_locators.h"
#include "rtti/scan-type-descriptors/scan_type_descriptors.h"
#include "rtti/scan-vtables/scan_vtables.h"
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <filesystem>

int main(int argc, char** argv) {
    auto start = std::chrono::steady_clock::now();
    if (attach()) {
        load_image();
        sync_page_cache();
        scan_type_descriptors();
        scan_locators();
        scan_vtables();
        scan_calls();
        scan_lea_refs();
        resolve_luau_gc();
        probe_string();
        scan_class_descriptors();
        derive_class_layout();
        scan_members();
        derive_member_layout();
        derive_accessor_layout();
        derive_func_layout();
        index_props();
        resolve_vtables();
        resolve_singletons();
        resolve_visual_engine();
        resolve_data_model();
        derive_instance_layout();
        index_instances();
        resolve_instances();
        resolve_humanoid();
        resolve_props();
        resolve_health();
        resolve_humanoid_state();
        resolve_value();
        resolve_content();
        resolve_aliases();
        resolve_walk_speed_check();
        resolve_chains();
        resolve_flags();
        resolve_cframe();
        resolve_primitive_pv();
        resolve_primitive_version();
        resolve_primitive_link();
        resolve_player_user_id();
        resolve_luau_page();
        resolve_anchored();
        resolve_viewport();
        resolve_world();
        resolve_vbptr();
        resolve_data_model_strings();
        resolve_gfx();
        resolve_entity_draw();
        resolve_cluster();
        resolve_part_cluster_update();
        resolve_binding_owner();
        resolve_com_slots(add_offset);
        resolve_chams();
        resolve_alloc();
        resolve_default_arena();
        resolve_instance_new();
        resolve_set_parent();
        resolve_bound_funcs();
        resolve_raycast();
        resolve_lighting();
        resolve_sky();
        resolve_variant();
        resolve_creator_table();
        resolve_task_scheduler();
        resolve_render_job();
        resolve_to_render_view();
        resolve_fflag();
        resolve_dummynode();
        resolve_touch_send();
        resolve_touch_push();
        auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - start).count();
        char exe[MAX_PATH];
        GetModuleFileNameA(nullptr, exe, MAX_PATH);
        std::filesystem::path path = argc > 1 ? std::filesystem::path(argv[1]) : std::filesystem::path(exe).parent_path() / "offsets.h";
        write_header(path.string().c_str(), query_version(), ms);
        printf("%zu offsets in %lld ms -> %s\n", g_offsets.size(), (long long)ms, std::filesystem::absolute(path).string().c_str());
        std::filesystem::path script = path.parent_path() / "warmup.lua";
        size_t hidden = write_warmup(script.string().c_str());
        printf("%zu properties are still hidden, run %s in game and dump again\n", hidden, script.string().c_str());
    } else {
        printf("could not attach to RobloxPlayerBeta.exe\n");
    }
    system("pause");
    return 0;
}
