#include "resolve/resolve-data-model/resolve_data_model.h"
#include "core/add-offset/add_offset.h"
#include "core/get-offset/get_offset.h"
#include "process/attach/attach.h"
#include "process/read-qword/read_qword.h"
#include "rtti/find-rtti-pointer/find_rtti_pointer.h"

void resolve_data_model() {
    uint64_t fake = read_qword(g_base + get_offset("FakeDataModel", "Pointer"));
    uint32_t off = 0;
    if (!find_rtti_pointer(fake, ".?AVDataModel@RBX@@", 0x800, off))
        return;
    add_offset("FakeDataModel", "RealDataModel", off);
    uint64_t real = read_qword(fake + off);
    if (find_rtti_pointer(real, ".?AVWorkspace@RBX@@", 0x600, off))
        add_offset("DataModel", "Workspace", off);
}
