#include "output/write-warmup/write_warmup.h"
#include "core/add-offset/add_offset.h"
#include "resolve/prop-rows/prop_rows.h"
#include <fstream>
#include <map>
#include <string>
#include <vector>

size_t write_warmup(const char* path) {
    // properties that stayed unresolved, grouped by class
    std::map<std::string, std::vector<std::string>> want;
    size_t n = 0;
    for (size_t i = 0; i < g_prop_rows_n; i++) {
        bool have = false;
        for (const Offset& o : g_offsets)
            have = have || (o.ns == g_prop_rows[i][0] && o.name == g_prop_rows[i][1]);
        if (!have) {
            want[g_prop_rows[i][0]].push_back(g_prop_rows[i][1]);
            n++;
        }
    }
    // the resolvers also read a few properties that are not on the list
    static const char* const more[][2] = {
        { "Workspace", "Gravity" }, { "Workspace", "FallenPartsDestroyHeight" }, { "Team", "TeamColor" }, { "Player", "CameraMaxZoomDistance" },
        { "Player", "CameraMinZoomDistance" }, { "Humanoid", "NetworkHumanoidState" }, { "BasePart", "Anchored" },
    };
    for (const auto& r : more)
        want[r[0]].push_back(r[1]);
    std::ofstream f(path, std::ios::binary);
    f << "-- Reads the properties whose code the game has not run yet, so the dumper can see it.\n"
      << "-- Run it inside the game, then run the dumper again.\n"
      << "local want = {\n";
    for (const auto& kv : want) {
        f << "    " << kv.first << " = { ";
        for (const std::string& p : kv.second)
            f << "\"" << p << "\", ";
        f << "},\n";
    }
    f << "}\n"
      << "local touched = {}\n"
      << "local function touch(inst, class)\n"
      << "    touched[class] = true\n"
      << "    for _, name in ipairs(want[class]) do\n"
      << "        pcall(function() return inst[name] end)\n"
      << "    end\n"
      << "end\n"
      << "local seen = {}\n"
      << "for _, inst in ipairs(game:GetDescendants()) do\n"
      << "    local class = inst.ClassName\n"
      << "    if not seen[class] then\n"
      << "        seen[class] = true\n"
      << "        for name in pairs(want) do\n"
      << "            if inst:IsA(name) then touch(inst, name) end\n"
      << "        end\n"
      << "    end\n"
      << "end\n"
      << "for class in pairs(want) do\n"
      << "    if not touched[class] then\n"
      << "        local ok, inst = pcall(Instance.new, class)\n"
      << "        if ok and inst then\n"
      << "            touch(inst, class)\n"
      << "            pcall(function() inst:Destroy() end)\n"
      << "        end\n"
      << "    end\n"
      << "end\n"
      << "print(\"warmup done\")\n";
    return n;
}
