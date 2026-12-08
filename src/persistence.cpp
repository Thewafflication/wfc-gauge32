#include "gauge.hpp"

#include <type_traits>

namespace wfc::gauge {
namespace {

constexpr LONG stream_version = 0x10000;
constexpr LONG stock_properties = 0x49;

struct StreamExchange {
    IStream& stream;
    bool reading;
    HRESULT status = S_OK;

    template <typename T>
    void Bytes(T& data) {
        if (FAILED(status)) {
            return;
        }
        ULONG transferred = 0;
        constexpr auto count = static_cast<ULONG>(sizeof(T));
        status = reading ? stream.Read(&data, count, &transferred)
                         : stream.Write(&data, count, &transferred);
        if (SUCCEEDED(status) && transferred != count) {
            status = reading ? STG_E_READFAULT : STG_E_WRITEFAULT;
        }
    }

    template <typename T>
    void Field(const wchar_t*, T& data) {
        Bytes(data);
    }

    template <typename T>
    void OptionalField(const wchar_t* name, T& data, T) {
        Field(name, data);
    }

    void Field(const wchar_t*, bool& data) {
        BYTE stored = data ? 1 : 0;
        Bytes(stored);
        data = stored != 0;
    }

    void Field(const wchar_t*, ATL::CComPtr<IPictureDisp>& picture) {
        BYTE tag = picture ? 0 : 0xff;
        Bytes(tag);
        if (FAILED(status) || tag == 0xff) {
            return;
        }

        if (reading) {
            CLSID id{};
            Bytes(id);
            if (FAILED(status)) {
                return;
            }
            if (tag != 0 || id != CLSID_StdPicture) {
                status = STG_E_INVALIDHEADER;
                return;
            }
            status =
                OleCreatePictureIndirect(nullptr, IID_IPictureDisp, FALSE,
                                         reinterpret_cast<void**>(&picture));
            if (FAILED(status)) {
                return;
            }
        }

        ATL::CComQIPtr<IPersistStream> object(picture);
        if (!object) {
            status = E_NOINTERFACE;
        } else if (reading) {
            status = object->Load(&stream);
        } else {
            CLSID id{};
            status = object->GetClassID(&id);
            if (SUCCEEDED(status)) {
                status = id == CLSID_StdPicture
                             ? OleSaveToStream(object, &stream)
                             : STG_E_CANTSAVE;
            }
        }
    }
};

struct BagExchange {
    IPropertyBag& bag;
    IErrorLog* log;
    bool reading;
    bool save_all = true;
    HRESULT status = S_OK;

    bool Read(const wchar_t* name, VARIANT& value) {
        const HRESULT hr = bag.Read(name, &value, log);
        if (hr != E_INVALIDARG) {
            status = hr;
        }
        return hr == S_OK;
    }

    template <typename T>
    void Field(const wchar_t* name, T& data) {
        if (FAILED(status)) {
            return;
        }
        ATL::CComVariant variant;
        if constexpr (std::is_same_v<T, bool>) {
            variant.vt = VT_BOOL;
            variant.boolVal = data ? VARIANT_TRUE : VARIANT_FALSE;
        } else if constexpr (std::is_same_v<T, short>) {
            variant.vt = VT_I2;
            variant.iVal = data;
        } else {
            variant.vt = VT_I4;
            variant.lVal = static_cast<LONG>(data);
        }

        if (!reading) {
            status = bag.Write(name, &variant);
        } else {
            ATL::CComVariant stored;
            stored.vt = variant.vt;
            if (Read(name, stored)) {
                status = VariantChangeType(&variant, &stored, 0, variant.vt);
                if (SUCCEEDED(status)) {
                    if constexpr (std::is_same_v<T, bool>) {
                        data = variant.boolVal != VARIANT_FALSE;
                    } else if constexpr (std::is_same_v<T, short>) {
                        data = variant.iVal;
                    } else {
                        data = static_cast<T>(variant.lVal);
                    }
                }
            }
        }
    }

    template <typename T>
    void OptionalField(const wchar_t* name, T& data, T baseline) {
        if (reading || save_all || data != baseline) {
            Field(name, data);
        }
    }

    void Field(const wchar_t* name, ATL::CComPtr<IPictureDisp>& picture) {
        if (FAILED(status)) {
            return;
        }
        if (!reading) {
            if (picture) {
                ATL::CComVariant variant(static_cast<IDispatch*>(picture.p));
                status = bag.Write(name, &variant);
            }
            return;
        }

        ATL::CComVariant stored;
        stored.vt = VT_DISPATCH;
        if (Read(name, stored)) {
            if (stored.vt == VT_DISPATCH && stored.pdispVal) {
                status =
                    stored.pdispVal->QueryInterface(IID_PPV_ARGS(&picture));
            } else if (stored.vt == VT_UNKNOWN && stored.punkVal) {
                status = stored.punkVal->QueryInterface(IID_PPV_ARGS(&picture));
            } else if (stored.vt != VT_EMPTY && stored.vt != VT_NULL &&
                       stored.vt != VT_DISPATCH && stored.vt != VT_UNKNOWN) {
                status = DISP_E_TYPEMISMATCH;
            }
        }
    }
};

template <typename Exchange>
HRESULT ExchangeState(Exchange& io, GaugeState& state, SIZEL& extent) {
    LONG version = stream_version;
    LONG flags = stock_properties;
    io.Field(L"_Version", version);
    io.Field(L"_ExtentX", extent.cx);
    io.Field(L"_ExtentY", extent.cy);
    io.Field(L"_StockProps", flags);

    if (FAILED(io.status)) {
        return io.status;
    }
    if (version != stream_version || (flags & ~stock_properties) != 0) {
        return STG_E_INVALIDHEADER;
    }
    const GaugeState defaults;
    constexpr LONG foreground_present = 0x01;
    constexpr LONG background_present = 0x08;
    constexpr LONG enabled_present = 0x40;
    if ((flags & foreground_present) != 0) {
        io.OptionalField(L"ForeColor", state.foreground, defaults.foreground);
    }
    if ((flags & background_present) != 0) {
        io.OptionalField(L"BackColor", state.background, defaults.background);
    }
    if ((flags & enabled_present) != 0) {
        io.OptionalField(L"Enabled", state.enabled, defaults.enabled);
    }
    io.OptionalField(L"InnerTop", state.top, defaults.top);
    io.OptionalField(L"InnerLeft", state.left, defaults.left);
    io.OptionalField(L"InnerRight", state.right, defaults.right);
    io.OptionalField(L"InnerBottom", state.bottom, defaults.bottom);
    io.OptionalField(L"Max", state.max, defaults.max);
    io.OptionalField(L"Min", state.min, defaults.min);
    io.OptionalField(L"Value", state.current, defaults.current);
    io.OptionalField(L"Style", state.shape, defaults.shape);
    io.OptionalField(L"Autosize", state.auto_size, defaults.auto_size);
    // The original property bag writes NeedleWidth even at its default.
    io.Field(L"NeedleWidth", state.needle);
    io.OptionalField(L"MousePointer", state.pointer, defaults.pointer);
    io.Field(L"Picture", state.face);
    io.Field(L"MouseIcon", state.cursor);
    return io.status;
}

bool Valid(const GaugeState& state, SIZEL extent) {
    return extent.cx >= 0 && extent.cy >= 0 && state.top >= 0 &&
           state.left >= 0 && state.right >= 0 && state.bottom >= 0 &&
           state.min >= 0 && state.max > state.min &&
           state.current >= state.min && state.current <= state.max &&
           state.shape >= 0 && state.shape <= 3 && state.needle >= 1 &&
           ((state.pointer >= 0 && state.pointer <= 15) || state.pointer == 99);
}

}  // namespace

STDMETHODIMP Gauge::GetClassID(CLSID* id) {
    if (!id) {
        return E_POINTER;
    }
    *id = class_id;
    return S_OK;
}

STDMETHODIMP Gauge::IsDirty() {
    return m_bRequiresSave ? S_OK : S_FALSE;
}

void Gauge::SetState(const GaugeState& state, SIZEL extent) {
    state_ = state;
    m_sizeNatural = m_sizeExtent = extent;
    SetDirty(FALSE);
    if (m_hWnd) {
        EnableWindow(state_.enabled);
    }
    FireViewChange();
}

STDMETHODIMP Gauge::InitNew() {
    SetState({}, default_extent);
    return S_OK;
}

STDMETHODIMP Gauge::Load(IStream* stream) {
    if (!stream) {
        return E_POINTER;
    }
    GaugeState loaded;
    SIZEL extent = default_extent;
    StreamExchange exchange{*stream, true};
    const HRESULT hr = ExchangeState(exchange, loaded, extent);
    if (FAILED(hr)) {
        return hr;
    }
    if (!Valid(loaded, extent) || !IsMouseIcon(loaded.cursor)) {
        return STG_E_INVALIDHEADER;
    }
    SetState(loaded, extent);
    return S_OK;
}

STDMETHODIMP Gauge::Save(IStream* stream, BOOL clear_dirty) {
    if (!stream) {
        return E_POINTER;
    }
    GaugeState current = state_;
    SIZEL extent = m_sizeExtent;
    StreamExchange exchange{*stream, false};
    const HRESULT hr = ExchangeState(exchange, current, extent);
    if (SUCCEEDED(hr) && clear_dirty) {
        SetDirty(FALSE);
    }
    return hr;
}

STDMETHODIMP Gauge::GetSizeMax(ULARGE_INTEGER* size) {
    if (!size) {
        return E_POINTER;
    }
    size->QuadPart = 0;
    ATL::CComPtr<IStream> stream;
    HRESULT hr = CreateStreamOnHGlobal(nullptr, TRUE, &stream);
    if (FAILED(hr)) {
        return hr;
    }
    hr = Save(stream, FALSE);
    if (FAILED(hr)) {
        return hr;
    }
    STATSTG stat{};
    hr = stream->Stat(&stat, STATFLAG_NONAME);
    if (SUCCEEDED(hr)) {
        *size = stat.cbSize;
    }
    return hr;
}

STDMETHODIMP Gauge::Load(IPropertyBag* bag, IErrorLog* log) {
    if (!bag) {
        return E_POINTER;
    }
    GaugeState loaded;
    SIZEL extent = default_extent;
    BagExchange exchange{*bag, log, true};
    const HRESULT hr = ExchangeState(exchange, loaded, extent);
    if (FAILED(hr)) {
        return hr;
    }
    if (!Valid(loaded, extent) || !IsMouseIcon(loaded.cursor)) {
        return STG_E_INVALIDHEADER;
    }
    SetState(loaded, extent);
    return S_OK;
}

STDMETHODIMP Gauge::Save(IPropertyBag* bag, BOOL clear_dirty, BOOL save_all) {
    if (!bag) {
        return E_POINTER;
    }
    GaugeState current = state_;
    SIZEL extent = m_sizeExtent;
    BagExchange exchange{*bag, nullptr, false, save_all != FALSE};
    const HRESULT hr = ExchangeState(exchange, current, extent);
    if (SUCCEEDED(hr) && clear_dirty) {
        SetDirty(FALSE);
    }
    return hr;
}

}  // namespace wfc::gauge
