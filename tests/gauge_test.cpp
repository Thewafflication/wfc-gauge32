#include "../src/gauge.hpp"

#include <iostream>

namespace {

using namespace wfc::gauge;

class Sink : public IDispatch {
public:
    STDMETHOD(QueryInterface)(REFIID id, void** out) override {
        if (!out) {
            return E_POINTER;
        }
        *out = nullptr;
        if (id != IID_IUnknown && id != IID_IDispatch && id != events_id) {
            return E_NOINTERFACE;
        }
        *out = static_cast<IDispatch*>(this);
        AddRef();
        return S_OK;
    }
    STDMETHOD_(ULONG, AddRef)() override { return ++refs; }
    STDMETHOD_(ULONG, Release)() override { return --refs; }
    STDMETHOD(GetTypeInfoCount)(UINT*) override { return E_NOTIMPL; }
    STDMETHOD(GetTypeInfo)(UINT, LCID, ITypeInfo**) override {
        return E_NOTIMPL;
    }
    STDMETHOD(GetIDsOfNames)(REFIID, LPOLESTR*, UINT, LCID, DISPID*) override {
        return E_NOTIMPL;
    }
    STDMETHOD(Invoke)(DISPID member, REFIID, LCID, WORD, DISPPARAMS* args,
                      VARIANT*, EXCEPINFO*, UINT*) override {
        if (member == change_event && args && args->cArgs == 0) {
            ++changes;
            return S_OK;
        }
        return DISP_E_MEMBERNOTFOUND;
    }

    ULONG refs = 1;
    int changes = 0;
};

bool Check(bool condition, const char* message) {
    if (!condition) {
        std::cerr << message << '\n';
    }
    return condition;
}

HRESULT Put(IDispatch& gauge, DISPID id, LONG number) {
    ATL::CComVariant input(number);
    DISPID put = DISPID_PROPERTYPUT;
    DISPPARAMS args{&input, &put, 1, 1};
    EXCEPINFO error{};
    HRESULT hr =
        gauge.Invoke(id, IID_NULL, LOCALE_USER_DEFAULT, DISPATCH_PROPERTYPUT,
                     &args, nullptr, &error, nullptr);
    if (hr == DISP_E_EXCEPTION) {
        hr = error.scode;
    }
    SysFreeString(error.bstrDescription);
    SysFreeString(error.bstrSource);
    SysFreeString(error.bstrHelpFile);
    return hr;
}

bool Get(IDispatch& gauge, DISPID id, VARTYPE type, LONG expected) {
    ATL::CComVariant result;
    DISPPARAMS no_args{};
    const auto hr =
        gauge.Invoke(id, IID_NULL, LOCALE_USER_DEFAULT, DISPATCH_PROPERTYGET,
                     &no_args, &result, nullptr, nullptr);
    const LONG actual = result.vt == VT_I2 ? result.iVal : result.lVal;
    return hr == S_OK && result.vt == type && actual == expected;
}

bool CheckAutomation(IClassFactory2& factory) {
    Sink sink;
    ATL::CComPtr<IDispatch> gauge;
    if (!Check(factory.CreateInstance(nullptr, IID_PPV_ARGS(&gauge)) == S_OK,
               "Cannot create a Gauge dispatch object")) {
        return false;
    }
    ATL::CComPtr<IDispatch> original_iid;
    ATL::CComPtr<IUnknown> legacy;
    ATL::CComBSTR key(L"legacy application key");
    LICINFO license{sizeof(LICINFO), FALSE, FALSE};
    if (!Check(
            gauge->QueryInterface(
                dispatch_id, reinterpret_cast<void**>(&original_iid)) == S_OK &&
                factory.GetLicInfo(&license) == S_OK && license.fLicVerified &&
                factory.CreateInstanceLic(nullptr, nullptr, IID_IUnknown, key,
                                          reinterpret_cast<void**>(&legacy)) ==
                    S_OK,
            "Dispatch IID or licensed activation failed")) {
        return false;
    }

    UINT type_count = 0;
    ATL::CComPtr<ITypeInfo> type;
    wchar_t name[] = L"vAlUe";
    LPOLESTR names[] = {name};
    DISPID id = DISPID_UNKNOWN;
    if (!Check(gauge->GetTypeInfoCount(&type_count) == S_OK &&
                   type_count == 1 &&
                   gauge->GetTypeInfo(0, LOCALE_USER_DEFAULT, &type) == S_OK &&
                   gauge->GetIDsOfNames(IID_NULL, names, 1, LOCALE_USER_DEFAULT,
                                        &id) == S_OK &&
                   id == value,
               "Type library or name lookup failed")) {
        return false;
    }
    ATL::CComQIPtr<IProvideClassInfo2> class_info(gauge);
    GUID source = GUID_NULL;
    ATL::CComPtr<ITypeInfo> coclass;
    if (!Check(class_info && class_info->GetClassInfo(&coclass) == S_OK &&
                   class_info->GetGUID(GUIDKIND_DEFAULT_SOURCE_DISP_IID,
                                       &source) == S_OK &&
                   source == events_id,
               "Gauge coclass or source interface is missing")) {
        return false;
    }
    ATL::CComQIPtr<IConnectionPointContainer> container(gauge);
    ATL::CComPtr<IConnectionPoint> events;
    DWORD cookie = 0;
    if (!Check(container &&
                   container->FindConnectionPoint(events_id, &events) == S_OK &&
                   events->Advise(&sink, &cookie) == S_OK,
               "Cannot connect to Gauge events")) {
        return false;
    }

    constexpr HRESULT invalid = static_cast<HRESULT>(0x800a017c);
    constexpr HRESULT readonly = static_cast<HRESULT>(0x800a017f);
    const bool result =
        Check(Get(*gauge, minimum, VT_I2, 0) &&
                  Get(*gauge, maximum, VT_I2, 100) &&
                  Get(*gauge, value, VT_I2, 0) &&
                  Get(*gauge, inner_left, VT_I2, 5) &&
                  Get(*gauge, style, VT_I4, 0),
              "Original property defaults or VARIANT types differ") &&
        Check(Put(*gauge, value, 80) == S_OK && sink.changes == 1 &&
                  Put(*gauge, value, 80) == S_OK && sink.changes == 1 &&
                  Put(*gauge, maximum, 60) == S_OK &&
                  Get(*gauge, value, VT_I2, 60) && sink.changes == 2,
              "Valid value changes did not fire the expected events") &&
        Check(Put(*gauge, value, -1) == invalid &&
                  Get(*gauge, value, VT_I2, 0) && sink.changes == 2 &&
                  Put(*gauge, minimum, 60) == invalid &&
                  Get(*gauge, minimum, VT_I2, 0),
              "Invalid input differs from original range behavior") &&
        Check(Put(*gauge, style, 3) == S_OK && Get(*gauge, style, VT_I4, 3) &&
                  Put(*gauge, style, 4) == invalid &&
                  Put(*gauge, needle_width, 0) == invalid &&
                  Put(*gauge, mouse_pointer, 16) == S_OK &&
                  Get(*gauge, mouse_pointer, VT_I4, 99) &&
                  Put(*gauge, DISPID_HWND, 123) == readonly,
              "Style, cursor or read-only property behavior differs");

    return Check(events->Unadvise(cookie) == S_OK, "Unadvise failed") && result;
}

bool CheckServer(HMODULE module) {
    using GetFactory = HRESULT(STDAPICALLTYPE*)(REFCLSID, REFIID, void**);
    using CanUnload = HRESULT(STDAPICALLTYPE*)();
    const auto get_factory = reinterpret_cast<GetFactory>(
        GetProcAddress(module, "DllGetClassObject"));
    const auto can_unload =
        reinterpret_cast<CanUnload>(GetProcAddress(module, "DllCanUnloadNow"));
    if (!Check(get_factory && can_unload &&
                   GetProcAddress(module, "DllRegisterServer") &&
                   GetProcAddress(module, "DllUnregisterServer"),
               "Gauge server exports are missing")) {
        return false;
    }
    ATL::CComPtr<IClassFactory2> factory;
    if (!Check(get_factory(class_id, IID_PPV_ARGS(&factory)) == S_OK,
               "Gauge class factory is missing")) {
        return false;
    }
    const bool result = CheckAutomation(*factory);
    factory.Release();
    return Check(can_unload() == S_OK, "Gauge server remained locked") &&
           result;
}

}  // namespace

int wmain(int argc, wchar_t** argv) {
    if (argc != 2 || FAILED(OleInitialize(nullptr))) {
        return 1;
    }
    const HMODULE module = LoadLibraryW(argv[1]);
    const bool result =
        Check(module != nullptr, "Could not load gauge32.ocx") &&
        CheckServer(module);
    if (module) {
        FreeLibrary(module);
    }
    OleUninitialize();
    return result ? 0 : 1;
}
