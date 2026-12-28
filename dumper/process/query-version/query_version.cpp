#include "process/query-version/query_version.h"
#include "process/attach/attach.h"
#include <filesystem>

std::string query_version() {
    wchar_t buf[MAX_PATH];
    DWORD n = MAX_PATH;
    QueryFullProcessImageNameW(g_proc, 0, buf, &n);
    return std::filesystem::path(buf).parent_path().filename().string();
}
