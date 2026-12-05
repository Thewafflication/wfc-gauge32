#include "../src/gauge.hpp"

#include <algorithm>
#include <array>
#include <iostream>
#include <map>
#include <span>
#include <string>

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

// Captures from the original control. The picture is a generated test
// bitmap.
constexpr std::array<BYTE, 48> default_stream{
    0x00, 0x00, 0x01, 0x00, 0x56, 0x0a, 0x00, 0x00, 0x2b, 0x05, 0x00, 0x00,
    0x49, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xff, 0xff, 0xff, 0x00,
    0x01, 0x05, 0x00, 0x05, 0x00, 0x05, 0x00, 0x05, 0x00, 0x64, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00, 0xff, 0xff,
};

constexpr std::array<BYTE, 174> faceBitmap_stream{
    0x00, 0x00, 0x01, 0x00, 0x56, 0x0a, 0x00, 0x00, 0x2b, 0x05, 0x00, 0x00,
    0x49, 0x00, 0x00, 0x00, 0x67, 0x45, 0x23, 0x00, 0x56, 0x34, 0x12, 0x00,
    0x00, 0x08, 0x00, 0x09, 0x00, 0x0a, 0x00, 0x0b, 0x00, 0xff, 0x7f, 0x00,
    0x00, 0xf4, 0x01, 0x02, 0x00, 0x01, 0xff, 0x7f, 0x00, 0x00, 0x00, 0x04,
    0x52, 0xe3, 0x0b, 0x91, 0x8f, 0xce, 0x11, 0x9d, 0xe3, 0x00, 0xaa, 0x00,
    0x4b, 0xb8, 0x51, 0x6c, 0x74, 0x00, 0x00, 0x66, 0x00, 0x00, 0x00, 0x42,
    0x4d, 0x66, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x36, 0x00, 0x00,
    0x00, 0x28, 0x00, 0x00, 0x00, 0x04, 0x00, 0x00, 0x00, 0x04, 0x00, 0x00,
    0x00, 0x01, 0x00, 0x18, 0x00, 0x00, 0x00, 0x00, 0x00, 0x30, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0xff,
};

class Bag : public IPropertyBag {
public:
    STDMETHOD(QueryInterface)(REFIID id, void** result) override {
        if (!result) {
            return E_POINTER;
        }
        *result = nullptr;
        if (id != IID_IUnknown && id != IID_IPropertyBag) {
            return E_NOINTERFACE;
        }
        *result = static_cast<IPropertyBag*>(this);
        AddRef();
        return S_OK;
    }
    STDMETHOD_(ULONG, AddRef)() override { return ++refs; }
    STDMETHOD_(ULONG, Release)() override { return --refs; }

    STDMETHOD(Read)(LPCOLESTR name, VARIANT* value, IErrorLog*) override {
        const auto found = entries.find(name);
        return found == entries.end() ? E_INVALIDARG
                                      : VariantCopy(value, &found->second);
    }
    STDMETHOD(Write)(LPCOLESTR name, VARIANT* value) override {
        return entries[name].Copy(value);
    }

    ULONG refs = 1;
    std::map<std::wstring, ATL::CComVariant> entries;
};

bool Rewind(IStream& stream) {
    return stream.Seek({}, STREAM_SEEK_SET, nullptr) == S_OK;
}

bool LoadFixture(IPersistStreamInit& persistence, std::span<const BYTE> bytes,
                 HRESULT expected = S_OK) {
    ATL::CComPtr<IStream> stream;
    return CreateStreamOnHGlobal(nullptr, TRUE, &stream) == S_OK &&
           stream->Write(bytes.data(), static_cast<ULONG>(bytes.size()),
                         nullptr) == S_OK &&
           Rewind(*stream) && persistence.Load(stream) == expected;
}

template <std::size_t Size>
bool CheckSave(IPersistStreamInit& persistence,
               const std::array<BYTE, Size>& expected) {
    ATL::CComPtr<IStream> stream;
    ULARGE_INTEGER size{};
    STATSTG stat{};
    std::array<BYTE, Size> data{};
    return persistence.GetSizeMax(&size) == S_OK && size.QuadPart >= Size &&
           CreateStreamOnHGlobal(nullptr, TRUE, &stream) == S_OK &&
           persistence.Save(stream, TRUE) == S_OK &&
           stream->Stat(&stat, STATFLAG_NONAME) == S_OK &&
           stat.cbSize.QuadPart == Size && Rewind(*stream) &&
           stream->Read(data.data(), static_cast<ULONG>(data.size()),
                        nullptr) == S_OK &&
           data == expected;
}

bool CheckPersistence(IClassFactory2& factory) {
    ATL::CComPtr<IDispatch> gauge;
    if (!Check(factory.CreateInstance(nullptr, IID_PPV_ARGS(&gauge)) == S_OK,
               "Cannot create Gauge for persistence tests")) {
        return false;
    }
    ATL::CComQIPtr<IPersistStreamInit> persist(gauge);
    ATL::CComQIPtr<IPersistPropertyBag> bag_persist(gauge);
    ATL::CComQIPtr<IPersistStorage> storage(gauge);
    if (!Check(persist && bag_persist && storage,
               "Gauge persistence interfaces are missing")) {
        return false;
    }

    Bag bag;
    CLSID id{};
    return Check(persist->GetClassID(&id) == S_OK && id == class_id &&
                     persist->InitNew() == S_OK &&
                     CheckSave(*persist, default_stream),
                 "Fresh save stream differs from the original") &&
           Check(LoadFixture(*persist, faceBitmap_stream) &&
                     Get(*gauge, maximum, VT_I2, 32767) &&
                     Get(*gauge, value, VT_I2, 500) &&
                     Get(*gauge, style, VT_I4, 2) &&
                     CheckSave(*persist, faceBitmap_stream),
                 "Legacy bitmap fixture did not round-trip") &&
           Check(LoadFixture(*persist, std::span(faceBitmap_stream).first(60),
                             STG_E_READFAULT) &&
                     Get(*gauge, value, VT_I2, 500) &&
                     persist->IsDirty() == S_FALSE,
                 "A truncated stream changed the current Gauge state") &&
           Check(bag_persist->Save(&bag, TRUE, TRUE) == S_OK &&
                     bag.entries.contains(L"Picture") &&
                     bag.entries.contains(L"_ExtentX") &&
                     bag.entries.at(L"Style").vt == VT_I2 &&
                     Put(*gauge, value, 15) == S_OK &&
                     persist->IsDirty() == S_OK &&
                     bag_persist->Load(&bag, nullptr) == S_OK &&
                     CheckSave(*persist, faceBitmap_stream) &&
                     persist->IsDirty() == S_FALSE,
                 "Legacy property bag did not round-trip");
}

bool CheckServer(HMODULE module, bool persistence) {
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
    const bool result =
        persistence ? CheckPersistence(*factory) : CheckAutomation(*factory);
    factory.Release();
    return Check(can_unload() == S_OK, "Gauge server remained locked") &&
           result;
}

}  // namespace

int wmain(int argc, wchar_t** argv) {
    if ((argc != 2 && argc != 3) || FAILED(OleInitialize(nullptr))) {
        return 1;
    }
    const HMODULE module = LoadLibraryW(argv[1]);
    const bool result =
        Check(module != nullptr, "Could not load gauge32.ocx") &&
        CheckServer(module, argc == 3);
    if (module) {
        FreeLibrary(module);
    }
    OleUninitialize();
    return result ? 0 : 1;
}
