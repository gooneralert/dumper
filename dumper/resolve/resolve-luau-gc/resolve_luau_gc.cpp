#include "resolve/resolve-luau-gc/resolve_luau_gc.h"
#include "resolve/resolve-luau-gc/luau_gc_globals.h"
#include "resolve/resolve-luau-gc/luau_gc_objects.h"
#include "resolve/resolve-luau-gc/luau_gc_pages.h"
#include "resolve/resolve-luau-gc/luau_gc_script_context.h"
#include "resolve/resolve-luau-gc/luau_gc_settable.h"

// Luau GC finder. Ported from docs/find_luau_gc_offsets.py and
// docs/luau_gc_offsets_guide.md. Every part only adds offsets it can prove
// from code shapes in the cached image; missing fields stay for the live
// heap fallbacks (resolve_luau_page / resolve_dummynode).
void resolve_luau_gc() {
    resolve_luau_gc_globals();
    resolve_luau_gc_script_context();
    resolve_luau_gc_pages();
    resolve_luau_gc_objects();
    resolve_luau_gc_settable();
}
