#include <atlbase.h>
#include <atlcom.h>
#include <cwchar>

namespace {

constexpr GUID libid_gauge = {
    0x7a080cc8, 0x26e2, 0x101b, {0xae, 0xbd, 4, 2, 0x1c, 0, 0x94, 2}};

class GaugeModule : public ATL::CAtlDllModuleT<GaugeModule> {
public:
    DECLARE_LIBID(libid_gauge)
};

GaugeModule module;

}  // namespace

BOOL WINAPI DllMain(HINSTANCE, DWORD reason, LPVOID reserved) {
    return module.DllMain(reason, reserved);
}

STDAPI DllCanUnloadNow() {
    return module.DllCanUnloadNow();
}

STDAPI DllGetClassObject(REFCLSID clsid, REFIID iid, void** result) {
    return module.DllGetClassObject(clsid, iid, result);
}

STDAPI DllRegisterServer() {
    return module.DllRegisterServer();
}

STDAPI DllUnregisterServer() {
    return module.DllUnregisterServer();
}

STDAPI DllInstall(BOOL install, PCWSTR command) {
    if (!command || std::wcscmp(command, L"user") != 0) {
        return E_INVALIDARG;
    }
    bool previous = false;
    HRESULT hr = ATL::AtlGetPerUserRegistration(&previous);
    if (FAILED(hr)) {
        return hr;
    }
    hr = ATL::AtlSetPerUserRegistration(true);
    if (FAILED(hr)) {
        return hr;
    }
    hr = install ? DllRegisterServer() : DllUnregisterServer();
    const HRESULT restore = ATL::AtlSetPerUserRegistration(previous);
    return FAILED(hr) ? hr : restore;
}
