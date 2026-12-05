#include "gauge.hpp"
#include "resource.h"

#include <array>
#include <bitset>
#include <limits>
#include <new>
#include <vector>

namespace wfc::gauge {
namespace {

enum class Editor { number, style, check };

struct Field {
    DISPID member;
    VARTYPE type;
    Editor editor = Editor::number;
    LONG minimum = 0;
};

constexpr std::array fields{Field{minimum, VT_I2},
                            Field{maximum, VT_I2, Editor::number, 1},
                            Field{value, VT_I2},
                            Field{style, VT_I4, Editor::style},
                            Field{inner_left, VT_I2},
                            Field{inner_right, VT_I2},
                            Field{inner_top, VT_I2},
                            Field{inner_bottom, VT_I2},
                            Field{needle_width, VT_I2, Editor::number, 1},
                            Field{autosize, VT_BOOL, Editor::check},
                            Field{DISPID_ENABLED, VT_BOOL, Editor::check}};

using EditMask = std::bitset<fields.size()>;
using Values = std::array<LONG, fields.size()>;

struct Range {
    LONG old_min = 0;
    LONG old_max = 0;
    LONG min = 0;
    LONG max = 0;
};

HRESULT Get(IDispatch& gauge, const Field& field, LONG& number) {
    ATL::CComVariant result;
    DISPPARAMS args{};
    const HRESULT hr =
        gauge.Invoke(field.member, IID_NULL, LOCALE_USER_DEFAULT,
                     DISPATCH_PROPERTYGET, &args, &result, nullptr, nullptr);
    if (FAILED(hr)) {
        return hr;
    }
    if (result.vt != field.type) {
        return DISP_E_TYPEMISMATCH;
    }
    if (result.vt == VT_I2) {
        number = result.iVal;
    } else if (result.vt == VT_BOOL) {
        number = result.boolVal != VARIANT_FALSE;
    } else {
        number = result.lVal;
    }
    return S_OK;
}

HRESULT Put(IDispatch& gauge, DISPID member, LONG number) {
    ATL::CComVariant input(number);
    DISPID setting = DISPID_PROPERTYPUT;
    DISPPARAMS args{&input, &setting, 1, 1};
    return gauge.Invoke(member, IID_NULL, LOCALE_USER_DEFAULT,
                        DISPATCH_PROPERTYPUT, &args, nullptr, nullptr, nullptr);
}

HRESULT GetRange(IDispatch& gauge, const Values& edits,
                 const EditMask& modified, Range& range) {
    HRESULT hr = Get(gauge, fields[0], range.old_min);
    if (SUCCEEDED(hr)) {
        hr = Get(gauge, fields[1], range.old_max);
    }
    if (FAILED(hr)) {
        return hr;
    }
    range.min = modified[0] ? edits[0] : range.old_min;
    range.max = modified[1] ? edits[1] : range.old_max;
    if (range.min >= range.max ||
        (modified[2] && (edits[2] < range.min || edits[2] > range.max))) {
        return E_INVALIDARG;
    }
    return S_OK;
}

HRESULT ApplyTo(IDispatch& gauge, const Values& edits,
                const EditMask& modified) {
    Range range;
    HRESULT hr = GetRange(gauge, edits, modified, range);
    if (FAILED(hr)) {
        return hr;
    }
    const bool max_first = range.min >= range.old_max;
    if (max_first && modified[1]) {
        hr = Put(gauge, maximum, range.max);
    }
    if (SUCCEEDED(hr) && modified[0]) {
        hr = Put(gauge, minimum, range.min);
    }
    if (SUCCEEDED(hr) && !max_first && modified[1]) {
        hr = Put(gauge, maximum, range.max);
    }
    for (std::size_t i = 2; SUCCEEDED(hr) && i < fields.size(); ++i) {
        if (modified[i]) {
            hr = Put(gauge, fields[i].member, edits[i]);
        }
    }
    return hr;
}

class ATL_NO_VTABLE GaugePage
    : public ATL::CComObjectRootEx<ATL::CComSingleThreadModel>,
      public ATL::CComCoClass<GaugePage, &page_id>,
      public ATL::IPropertyPageImpl<GaugePage>,
      public ATL::CDialogImpl<GaugePage> {
public:
    enum { IDD = GAUGE_PAGE_DIALOG };

    DECLARE_REGISTRY_RESOURCEID(GAUGE_PAGE_REGISTRY)
    DECLARE_NOT_AGGREGATABLE(GaugePage)

    BEGIN_COM_MAP(GaugePage)
    COM_INTERFACE_ENTRY(IPropertyPage)
    END_COM_MAP()

    BEGIN_MSG_MAP(GaugePage)
    MESSAGE_HANDLER(WM_INITDIALOG, OnInit)
    COMMAND_RANGE_HANDLER(GAUGE_MIN, GAUGE_ENABLED, OnEdit)
    END_MSG_MAP()

    GaugePage() { m_dwTitleID = GAUGE_PAGE_TITLE; }

    STDMETHOD(Activate)(HWND parent, LPCRECT rect, BOOL modal) override {
        if (m_hWnd) {
            return E_UNEXPECTED;
        }
        const HRESULT hr =
            IPropertyPageImpl<GaugePage>::Activate(parent, rect, modal);
        return SUCCEEDED(hr) && !m_hWnd ? E_FAIL : hr;
    }

    STDMETHOD(SetObjects)(ULONG count, IUnknown** objects) override {
        if (count != 0 && !objects) {
            return E_POINTER;
        }

        std::vector<ATL::CComPtr<IDispatch>> targets;
        try {
            targets.reserve(count);
            for (ULONG i = 0; i < count; ++i) {
                ATL::CComPtr<IDispatch> gauge;
                if (!objects[i] ||
                    FAILED(objects[i]->QueryInterface(
                        dispatch_id, reinterpret_cast<void**>(&gauge)))) {
                    return E_NOINTERFACE;
                }
                targets.emplace_back(std::move(gauge));
            }
        } catch (const std::bad_alloc&) {
            return E_OUTOFMEMORY;
        }
        objects_.swap(targets);
        if (m_hWnd) {
            Populate();
        }
        MarkDirty(false);
        return S_OK;
    }

    STDMETHOD(Apply)() override {
        if (!modified_.any()) {
            return S_OK;
        }
        Values edits{};
        if (!ReadEdits(edits)) {
            return E_INVALIDARG;
        }
        for (auto& object : objects_) {
            Range range;
            const HRESULT hr = GetRange(*object, edits, modified_, range);
            if (FAILED(hr)) {
                return hr;
            }
        }
        for (auto& object : objects_) {
            const HRESULT hr = ApplyTo(*object, edits, modified_);
            if (FAILED(hr)) {
                return hr;
            }
        }
        MarkDirty(false);
        return S_OK;
    }

private:
    void MarkDirty(bool dirty) {
        if (dirty != (m_bDirty != FALSE)) {
            m_bDirty = dirty;
            if (m_pPageSite) {
                m_pPageSite->OnStatusChange(dirty ? PROPPAGESTATUS_DIRTY
                                                  : PROPPAGESTATUS_CLEAN);
            }
        }
        if (!dirty) {
            modified_.reset();
        }
    }

    void Populate() {
        initializing_ = true;
        for (std::size_t i = 0; i < fields.size(); ++i) {
            const int id = GAUGE_MIN + static_cast<int>(i);
            LONG number = 0;
            const bool valid =
                !objects_.empty() &&
                SUCCEEDED(Get(*objects_.front(), fields[i], number));
            ::EnableWindow(GetDlgItem(id), valid);
            if (fields[i].editor == Editor::style) {
                SendDlgItemMessage(id, CB_SETCURSEL, valid ? number : -1);
            } else if (fields[i].editor == Editor::check) {
                CheckDlgButton(id,
                               valid && number ? BST_CHECKED : BST_UNCHECKED);
            } else if (valid) {
                SetDlgItemInt(id, static_cast<UINT>(number), FALSE);
            } else {
                SetDlgItemText(id, L"");
            }
        }
        initializing_ = false;
    }

    bool ReadEdits(Values& edits) {
        for (std::size_t i = 0; i < fields.size(); ++i) {
            if (!modified_[i]) {
                continue;
            }
            const int id = GAUGE_MIN + static_cast<int>(i);
            if (fields[i].editor == Editor::style) {
                const LRESULT option = SendDlgItemMessage(id, CB_GETCURSEL);
                if (option == CB_ERR) {
                    return false;
                }
                edits[i] = static_cast<LONG>(option);
            } else if (fields[i].editor == Editor::check) {
                edits[i] = IsDlgButtonChecked(id) == BST_CHECKED;
            } else {
                BOOL valid = FALSE;
                const UINT number = GetDlgItemInt(id, &valid, FALSE);
                if (!valid || number < static_cast<UINT>(fields[i].minimum) ||
                    number >
                        static_cast<UINT>(std::numeric_limits<short>::max())) {
                    ::SetFocus(GetDlgItem(id));
                    return false;
                }
                edits[i] = static_cast<LONG>(number);
            }
        }
        return true;
    }

    LRESULT OnInit(UINT, WPARAM, LPARAM, BOOL&) {
        for (PCWSTR choice : {L"Horizontal bar", L"Vertical bar",
                              L"Semicircular needle", L"Circular needle"}) {
            SendDlgItemMessage(GAUGE_STYLE, CB_ADDSTRING, 0,
                               reinterpret_cast<LPARAM>(choice));
        }
        Populate();
        return TRUE;
    }

    LRESULT OnEdit(WORD notification, WORD id, HWND, BOOL& handled) {
        const auto index = static_cast<std::size_t>(id - GAUGE_MIN);
        const Editor editor = fields[index].editor;
        if (!initializing_ &&
            ((editor == Editor::number && notification == EN_CHANGE) ||
             (editor == Editor::style && notification == CBN_SELCHANGE) ||
             (editor == Editor::check && notification == BN_CLICKED))) {
            modified_.set(index);
            MarkDirty(true);
        }
        handled = FALSE;
        return 0;
    }

    std::vector<ATL::CComPtr<IDispatch>> objects_;
    EditMask modified_;
    bool initializing_ = false;
};

OBJECT_ENTRY_AUTO(page_id, GaugePage)

}  // namespace
}  // namespace wfc::gauge
