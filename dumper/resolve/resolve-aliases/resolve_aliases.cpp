#include "resolve/resolve-aliases/resolve_aliases.h"
#include "core/add-offset/add_offset.h"
#include "reflect/index-props/index_props.h"

void resolve_aliases() {
    struct Row {
        const char* ns;
        const char* field;
        const char* klass;
        const char* prop;
        // the field is read straight from the instance before a lookup turns it into the property value
        bool loose;
    };
    static const Row rows[] = {
        { "Humanoid", "WalkSpeed", "Humanoid", "WalkSpeed" },
        { "Humanoid", "Walkspeed", "Humanoid", "WalkSpeed" },
        { "BasePart", "Color3", "BasePart", "BrickColor", true },
        { "Humanoid", "MoveToPoint", "Humanoid", "WalkToPoint" },
        { "Humanoid", "MoveToPart", "Humanoid", "WalkToPart" },
        { "Team", "BrickColor", "Team", "TeamColor" },
        { "Player", "MaxZoomDistance", "Player", "CameraMaxZoomDistance" },
        { "Player", "MinZoomDistance", "Player", "CameraMinZoomDistance" },
        { "Player", "Team", "Player", "Team" },
        { "Camera", "ViewportSize", "Camera", "ViewportSize" },
        { "GuiBase2D", "AbsolutePosition", "GuiBase2d", "AbsolutePosition" },
        { "GuiBase2D", "AbsoluteRotation", "GuiBase2d", "AbsoluteRotation" },
        { "GuiBase2D", "AbsoluteSize", "GuiBase2d", "AbsoluteSize" },
        { "SpawnLocation", "ForcefieldDuration", "SpawnLocation", "Duration" },
        { "Tool", "Tooltip", "Tool", "ToolTip" },
        { "BasePart", "Shape", "Part", "Shape" },
    };
    for (const Row& r : rows) {
        auto it = g_props.find(std::string(r.klass) + "." + r.prop);
        if (it != g_props.end() && it->second.ok && (!it->second.ind || it->second.ref || r.loose))
            add_offset(r.ns, r.field, it->second.off);
    }
}
