#include <atlbase.h>
#include <atlcom.h>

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
