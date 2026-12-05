#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <winver.h>

#include <cstdio>
#include <cwchar>
#include <filesystem>
#include <string>
#include <vector>

namespace {

bool version_text(const std::vector<BYTE>& resource, const wchar_t* key,
                  const wchar_t* expected) {
    void* value = nullptr;
    UINT length = 0;
    if (VerQueryValueW(resource.data(), key, &value, &length) == FALSE ||
        length == 0 ||
        std::wcscmp(static_cast<const wchar_t*>(value), expected) != 0) {
        std::fwprintf(stderr, L"Version field %ls should be %ls.\n", key,
                      expected);
        return false;
    }
    return true;
}

}  // namespace

int wmain(int argc, wchar_t** argv) {
    if (argc != 5) {
        std::fputs("Expected the OCX path, filename, version and target.\n",
                   stderr);
        return 1;
    }
    const std::filesystem::path path{argv[1]};
    if (path.filename() != argv[2]) {
        std::fwprintf(stderr, L"Expected %ls, got %ls.\n", argv[2], argv[1]);
        return 1;
    }

    DWORD unused = 0;
    const DWORD size = GetFileVersionInfoSizeW(path.c_str(), &unused);
    std::vector<BYTE> resource(size);
    if (size == 0 ||
        GetFileVersionInfoW(path.c_str(), 0, size, resource.data()) == FALSE) {
        std::fwprintf(stderr, L"Could not read version resource of %ls.\n",
                      path.c_str());
        return 1;
    }
    const std::wstring comments = std::wstring{L"Targets "} + argv[4];
    if (!version_text(resource, L"\\StringFileInfo\\040904B0\\OriginalFilename",
                      argv[2]) ||
        !version_text(resource, L"\\StringFileInfo\\040904B0\\FileVersion",
                      argv[3]) ||
        !version_text(resource, L"\\StringFileInfo\\040904B0\\Comments",
                      comments.c_str())) {
        return 1;
    }

    const HMODULE module = LoadLibraryW(path.c_str());
    if (module == nullptr) {
        std::fwprintf(stderr, L"Could not load %ls (error %lu).\n",
                      path.c_str(), GetLastError());
        return 1;
    }
    if (FreeLibrary(module) == FALSE) {
        std::fwprintf(stderr, L"Could not unload %ls (error %lu).\n",
                      path.c_str(), GetLastError());
        return 1;
    }
    std::wprintf(L"Loaded and unloaded %ls.\n", path.c_str());
    return 0;
}
