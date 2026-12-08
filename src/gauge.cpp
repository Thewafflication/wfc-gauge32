#include "gauge.hpp"

#include <algorithm>
#include <array>

namespace wfc::gauge {
namespace {

constexpr auto invalid_value = static_cast<HRESULT>(0x800a017c);
constexpr auto read_only = static_cast<HRESULT>(0x800a017f);
constexpr auto invalid_picture = static_cast<HRESULT>(0x800a01e1);

HRESULT TypeInfo(REFGUID id, ITypeInfo** result) {
    if (!result) {
        return E_POINTER;
    }
    *result = nullptr;
    ATL::CComPtr<ITypeLib> library;
    ATL::CComBSTR path;
    const HRESULT hr = ATL::AtlLoadTypeLib(
        ATL::_AtlBaseModule.GetModuleInstance(), nullptr, &path, &library);
    return FAILED(hr) ? hr : library->GetTypeInfoOfGuid(id, result);
}

HRESULT EmptyPicture(IPictureDisp** result) {
    return OleCreatePictureIndirect(nullptr, IID_IPictureDisp, FALSE,
                                    reinterpret_cast<void**>(result));
}

HRESULT ReportPropertyError(HRESULT hr, EXCEPINFO* error) {
    if (hr != invalid_value && hr != read_only && hr != invalid_picture) {
        return hr;
    }
    if (error) {
        const auto description =
            SysAllocString(hr == read_only ? L"Property is read-only"
                                           : L"Invalid Property Value");
        *error = EXCEPINFO{0, 0,       nullptr, description, nullptr,
                           0, nullptr, nullptr, hr};
    }
    return DISP_E_EXCEPTION;
}

}  // namespace

Gauge::Gauge() {
    m_bWindowOnly = TRUE;
    m_sizeNatural = m_sizeExtent = default_extent;
}

STDMETHODIMP Gauge::GetTypeInfoCount(UINT* count) {
    if (!count) {
        return E_POINTER;
    }
    *count = 1;
    return S_OK;
}

STDMETHODIMP Gauge::GetTypeInfo(UINT index, LCID, ITypeInfo** info) {
    if (index != 0) {
        if (info) {
            *info = nullptr;
        }
        return DISP_E_BADINDEX;
    }
    return TypeInfo(dispatch_id, info);
}

STDMETHODIMP Gauge::GetClassInfo(ITypeInfo** info) {
    return TypeInfo(class_id, info);
}

STDMETHODIMP Gauge::GetGUID(DWORD kind, GUID* result) {
    if (!result) {
        return E_POINTER;
    }
    *result = GUID_NULL;
    if (kind != GUIDKIND_DEFAULT_SOURCE_DISP_IID) {
        return E_INVALIDARG;
    }
    *result = events_id;
    return S_OK;
}

STDMETHODIMP Gauge::GetIDsOfNames(REFIID iid, LPOLESTR* names, UINT count,
                                  LCID locale, DISPID* ids) {
    if (iid != IID_NULL) {
        return DISP_E_UNKNOWNINTERFACE;
    }
    if (!names || !ids) {
        return E_POINTER;
    }
    if (count == 0) {
        return E_INVALIDARG;
    }
    ATL::CComPtr<ITypeInfo> info;
    const HRESULT hr = GetTypeInfo(0, locale, &info);
    return FAILED(hr) ? hr : DispGetIDsOfNames(info, names, count, ids);
}

STDMETHODIMP Gauge::Invoke(DISPID member, REFIID iid, LCID locale, WORD flags,
                           DISPPARAMS* args, VARIANT* result, EXCEPINFO* error,
                           UINT* bad_arg) {
    if (iid != IID_NULL) {
        return DISP_E_UNKNOWNINTERFACE;
    }
    if (!args) {
        return E_POINTER;
    }
    if (result) {
        VariantInit(result);
    }
    if ((flags & (DISPATCH_PROPERTYPUT | DISPATCH_PROPERTYPUTREF)) != 0) {
        if (args->cArgs != 1 || !args->rgvarg) {
            return DISP_E_BADPARAMCOUNT;
        }
        if (args->cNamedArgs != 1 || !args->rgdispidNamedArgs ||
            args->rgdispidNamedArgs[0] != DISPID_PROPERTYPUT) {
            return DISP_E_PARAMNOTFOUND;
        }
        const HRESULT hr = SetProperty(member, locale, args->rgvarg[0]);
        if (bad_arg && (hr == DISP_E_TYPEMISMATCH || hr == DISP_E_OVERFLOW)) {
            *bad_arg = 0;
        }
        return ReportPropertyError(hr, error);
    }
    if (args->cArgs != 0) {
        return DISP_E_BADPARAMCOUNT;
    }
    if (args->cNamedArgs != 0) {
        return DISP_E_NONAMEDARGS;
    }
    if ((flags & DISPATCH_METHOD) != 0 &&
        (member == DISPID_REFRESH || member == DISPID_ABOUTBOX)) {
        return CallMethod(member);
    }
    if ((flags & DISPATCH_PROPERTYGET) != 0) {
        ATL::CComVariant unused;
        return GetProperty(member, result ? *result : unused);
    }
    return DISP_E_MEMBERNOTFOUND;
}

HRESULT Gauge::GetProperty(DISPID member, VARIANT& result) {
    result.vt = VT_I2;
    switch (member) {
        case inner_top:
            result.iVal = state_.top;
            break;
        case inner_left:
            result.iVal = state_.left;
            break;
        case inner_right:
            result.iVal = state_.right;
            break;
        case inner_bottom:
            result.iVal = state_.bottom;
            break;
        case minimum:
            result.iVal = state_.min;
            break;
        case maximum:
            result.iVal = state_.max;
            break;
        case value:
            result.iVal = state_.current;
            break;
        case needle_width:
            result.iVal = state_.needle;
            break;
        case style:
        case mouse_pointer:
            result.vt = VT_I4;
            result.lVal = member == style ? state_.shape : state_.pointer;
            break;
        case DISPID_HWND:
            result.vt = VT_I4;
            result.lVal = HandleToLong(m_hWnd);
            break;
        case DISPID_BACKCOLOR:
        case DISPID_FORECOLOR:
            result.vt = VT_I4;
            result.lVal = static_cast<LONG>(member == DISPID_BACKCOLOR
                                                ? state_.background
                                                : state_.foreground);
            break;
        case autosize:
        case DISPID_ENABLED:
            result.vt = VT_BOOL;
            result.boolVal =
                (member == autosize ? state_.auto_size : state_.enabled)
                    ? VARIANT_TRUE
                    : VARIANT_FALSE;
            break;
        case picture:
        case mouse_icon: {
            auto& image = member == picture ? state_.face : state_.cursor;
            if (!image) {
                const HRESULT hr = EmptyPicture(&image);
                if (FAILED(hr)) {
                    result.vt = VT_EMPTY;
                    return hr;
                }
            }
            result.vt = VT_DISPATCH;
            result.pdispVal = image;
            result.pdispVal->AddRef();
            break;
        }
        default:
            result.vt = VT_EMPTY;
            return DISP_E_MEMBERNOTFOUND;
    }
    return S_OK;
}

HRESULT Gauge::SetProperty(DISPID member, LCID locale, VARIANT& input) {
    VARTYPE type = VT_I2;
    switch (member) {
        case DISPID_HWND:
            return read_only;
        case picture:
        case mouse_icon:
            return SetPicture(member, input);
        case style:
        case mouse_pointer:
        case DISPID_BACKCOLOR:
        case DISPID_FORECOLOR:
            type = VT_I4;
            break;
        case autosize:
        case DISPID_ENABLED:
            type = VT_BOOL;
            break;
        case inner_top:
        case inner_left:
        case inner_right:
        case inner_bottom:
        case needle_width:
        case minimum:
        case maximum:
        case value:
            break;
        default:
            return DISP_E_MEMBERNOTFOUND;
    }

    ATL::CComVariant converted;
    HRESULT hr = VariantChangeTypeEx(&converted, &input, locale,
                                     VARIANT_NOVALUEPROP, type);
    if (FAILED(hr)) {
        return hr;
    }
    switch (member) {
        case minimum:
        case maximum:
        case value:
            return SetRange(member, converted.iVal);
        case style:
            if (converted.lVal < 0 || converted.lVal > 3) {
                return invalid_value;
            }
            state_.shape = static_cast<short>(converted.lVal);
            break;
        case mouse_pointer:
            if (converted.lVal < 0) {
                return invalid_value;
            }
            state_.pointer =
                converted.lVal > 15 ? 99 : static_cast<short>(converted.lVal);
            break;
        case autosize:
            state_.auto_size = converted.boolVal != VARIANT_FALSE;
            break;
        case DISPID_ENABLED:
        case DISPID_BACKCOLOR:
        case DISPID_FORECOLOR:
            if (m_nFreezeEvents == 0 && FireOnRequestEdit(member) == S_FALSE) {
                return S_FALSE;
            }
            if (member == DISPID_ENABLED) {
                state_.enabled = converted.boolVal != VARIANT_FALSE;
                if (m_hWnd) {
                    EnableWindow(state_.enabled);
                }
            } else if (member == DISPID_BACKCOLOR) {
                state_.background = static_cast<OLE_COLOR>(converted.lVal);
            } else {
                state_.foreground = static_cast<OLE_COLOR>(converted.lVal);
            }
            if (m_nFreezeEvents == 0) {
                FireOnChanged(member);
            }
            break;
        default:
            return SetNumber(member, converted.iVal);
    }
    PropertyChanged(member);
    return S_OK;
}

HRESULT Gauge::SetNumber(DISPID member, short input) {
    if (input < 0 || (member == needle_width && input == 0)) {
        return invalid_value;
    }
    if (member == needle_width) {
        state_.needle = input;
    } else {
        const std::array<short*, 4> insets = {&state_.top, &state_.left,
                                              &state_.right, &state_.bottom};
        *insets[static_cast<std::size_t>(member - inner_top)] = input;
    }
    PropertyChanged(member);
    return S_OK;
}

HRESULT Gauge::SetRange(DISPID member, LONG input) {
    const LONG old_value = state_.current;
    if (member == value) {
        const LONG low = state_.min;
        const LONG high = state_.max;
        if (input < low || input > high) {
            const LONG bound = input < low ? low : high;
            state_.current = static_cast<short>(bound);
            if (old_value != bound) {
                PropertyChanged(member);
            }
            return invalid_value;
        }
        if (old_value != input) {
            state_.current = static_cast<short>(input);
            PropertyChanged(member);
            FireEvent(change_event);
        }
        return S_OK;
    }

    if (member == minimum) {
        if (input < 0 || input >= state_.max) {
            return invalid_value;
        }
        state_.min = static_cast<short>(input);
    } else if (member == maximum) {
        if (input <= state_.min) {
            return invalid_value;
        }
        state_.max = static_cast<short>(input);
    }
    const LONG clamped = std::clamp<LONG>(old_value, state_.min, state_.max);
    state_.current = static_cast<short>(clamped);
    PropertyChanged(member);
    if (old_value != clamped) {
        FireEvent(change_event);
    }
    return S_OK;
}

bool Gauge::IsMouseIcon(IPictureDisp* image) {
    if (!image) {
        return true;
    }
    ATL::CComQIPtr<IPicture> cursor(image);
    short type = PICTYPE_UNINITIALIZED;
    return cursor && SUCCEEDED(cursor->get_Type(&type)) &&
           (type == PICTYPE_NONE || type == PICTYPE_ICON);
}

HRESULT Gauge::SetPicture(DISPID member, const VARIANT& input) {
    ATL::CComVariant copy;
    HRESULT hr = VariantCopyInd(&copy, &input);
    if (FAILED(hr)) {
        return hr;
    }
    ATL::CComPtr<IPictureDisp> image;
    IUnknown* object = nullptr;
    switch (copy.vt) {
        case VT_UNKNOWN:
            object = copy.punkVal;
            break;
        case VT_DISPATCH:
            object = copy.pdispVal;
            break;
        default:
            return DISP_E_TYPEMISMATCH;
    }
    if (object) {
        hr = object->QueryInterface(IID_PPV_ARGS(&image));
        if (hr == E_NOINTERFACE) {
            return DISP_E_TYPEMISMATCH;
        }
    }
    if (FAILED(hr)) {
        return hr;
    }
    if (member == mouse_icon && !IsMouseIcon(image)) {
        return invalid_picture;
    }
    (member == picture ? state_.face : state_.cursor) = image;
    PropertyChanged(member);
    return S_OK;
}

HRESULT Gauge::CallMethod(DISPID member) {
    if (member == DISPID_ABOUTBOX) {
        ::MessageBoxW(m_hWnd, L"WFC Gauge Control", L"About Gauge",
                      MB_OK | MB_ICONINFORMATION);
    } else {
        FireViewChange();
        if (m_hWnd) {
            UpdateWindow();
        }
    }
    return S_OK;
}

void Gauge::PropertyChanged(DISPID member) {
    SetDirty(TRUE);
    if (member == picture || member == autosize) {
        FitToPicture();
    }
    FireViewChange();
}

void Gauge::FireEvent(DISPID member, VARIANT* args, UINT count) {
    if (m_nFreezeEvents > 0) {
        return;
    }
    auto& connections = IConnectionPointImpl<Gauge, &events_id>::m_vec;
    const int size = connections.GetSize();
    for (int i = 0; i < size; ++i) {
        ATL::CComPtr<IUnknown> entry = connections.GetAt(i);
        ATL::CComQIPtr<IDispatch> sink(entry);
        if (sink) {
            DISPPARAMS parameters{args, nullptr, count, 0};
            sink->Invoke(member, IID_NULL, LOCALE_USER_DEFAULT, DISPATCH_METHOD,
                         &parameters, nullptr, nullptr, nullptr);
        }
    }
}

OBJECT_ENTRY_AUTO(class_id, Gauge)

}  // namespace wfc::gauge
