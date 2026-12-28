#include "resolve/resolve-value/resolve_value.h"
#include "core/add-offset/add_offset.h"
#include "reflect/index-props/index_props.h"
#include <map>

void resolve_value() {
    // the value objects share one base, so their Value property sits at the same offset
    std::map<uint64_t, int> votes;
    for (const char* k : { "IntValue.Value", "NumberValue.Value", "BoolValue.Value", "StringValue.Value" }) {
        auto it = g_props.find(k);
        if (it != g_props.end() && it->second.ok && !it->second.ind)
            votes[it->second.off]++;
    }
    for (const auto& kv : votes)
        if (kv.second > 1) {
            add_offset("Value", "Value", kv.first);
            add_offset("Misc", "Value", kv.first);
        }
}
