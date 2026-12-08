#pragma once

#include <atlbase.h>
#include <atlcom.h>
#include <atlctl.h>

namespace wfc::gauge {

inline constexpr GUID class_id = {
    0x7a080cc5, 0x26e2, 0x101b, {0xae, 0xbd, 4, 2, 0x1c, 0, 0x94, 2}};
inline constexpr GUID dispatch_id = {
    0x7a080cc6, 0x26e2, 0x101b, {0xae, 0xbd, 4, 2, 0x1c, 0, 0x94, 2}};
inline constexpr GUID events_id = {
    0x7a080cc7, 0x26e2, 0x101b, {0xae, 0xbd, 4, 2, 0x1c, 0, 0x94, 2}};
inline constexpr GUID page_id = {
    0xc7d6d444, 0x7fde, 0x101b, {0xaf, 0xf8, 0, 0xaa, 0, 0x3e, 0x17, 0}};

constexpr DISPID mouse_pointer = 1;
constexpr DISPID inner_top = 2;
constexpr DISPID inner_left = 3;
constexpr DISPID inner_right = 4;
constexpr DISPID inner_bottom = 5;
constexpr DISPID minimum = 6;
constexpr DISPID maximum = 7;
constexpr DISPID value = 8;
constexpr DISPID style = 9;
constexpr DISPID autosize = 10;
constexpr DISPID picture = 11;
constexpr DISPID needle_width = 12;
constexpr DISPID mouse_icon = 13;
constexpr DISPID change_event = 1;
inline constexpr SIZEL default_extent{2646, 1323};

struct GaugeState {
    OLE_COLOR foreground = RGB(0, 0, 0);
    OLE_COLOR background = RGB(255, 255, 255);
    bool enabled = true;
    short top = 5;
    short left = 5;
    short right = 5;
    short bottom = 5;
    short max = 100;
    short min = 0;
    short current = 0;
    short shape = 0;
    bool auto_size = false;
    short needle = 1;
    short pointer = 0;
    ATL::CComPtr<IPictureDisp> face;
    ATL::CComPtr<IPictureDisp> cursor;
};

struct GaugeLicense {
    static BOOL IsLicenseValid() { return TRUE; }
    static BOOL VerifyLicenseKey(BSTR) { return TRUE; }
    static BOOL GetLicenseKey(DWORD reserved, BSTR* key) {
        if (reserved != 0) {
            return FALSE;
        }
        *key = SysAllocString(L"WFC Gauge");
        return *key != nullptr;
    }
};

class ATL_NO_VTABLE Gauge
    : public ATL::CComObjectRootEx<ATL::CComSingleThreadModel>,
      public ATL::CComCoClass<Gauge, &class_id>,
      public ATL::CComControl<Gauge>,
      public IDispatch,
      public IProvideClassInfo2,
      public ATL::IOleControlImpl<Gauge>,
      public ATL::IOleObjectImpl<Gauge>,
      public ATL::IOleInPlaceActiveObjectImpl<Gauge>,
      public ATL::IOleInPlaceObjectWindowlessImpl<Gauge>,
      public ATL::IViewObjectExImpl<Gauge>,
      public IPersistStreamInit,
      public ATL::IPersistStorageImpl<Gauge>,
      public IPersistPropertyBag,
      public ATL::ISpecifyPropertyPagesImpl<Gauge>,
      public ATL::IPerPropertyBrowsingImpl<Gauge>,
      public ATL::IConnectionPointContainerImpl<Gauge>,
      public ATL::IPropertyNotifySinkCP<Gauge>,
      public ATL::IConnectionPointImpl<Gauge, &events_id> {
public:
    Gauge();

    DECLARE_REGISTRY_RESOURCEID(101)
    DECLARE_CLASSFACTORY2(GaugeLicense)
    DECLARE_NOT_AGGREGATABLE(Gauge)
    DECLARE_WND_CLASS_EX(L"WFC.Gauge32", CS_DBLCLKS, -1)
    DECLARE_OLEMISC_STATUS(OLEMISC_RECOMPOSEONRESIZE | OLEMISC_CANTLINKINSIDE |
                           OLEMISC_INSIDEOUT | OLEMISC_SIMPLEFRAME |
                           OLEMISC_ACTIVATEWHENVISIBLE |
                           OLEMISC_SETCLIENTSITEFIRST)
    DECLARE_VIEW_STATUS(VIEWSTATUS_SOLIDBKGND | VIEWSTATUS_OPAQUE)

    BEGIN_COM_MAP(Gauge)
    COM_INTERFACE_ENTRY(IDispatch)
    COM_INTERFACE_ENTRY_IID(dispatch_id, IDispatch)
    COM_INTERFACE_ENTRY(IProvideClassInfo)
    COM_INTERFACE_ENTRY(IProvideClassInfo2)
    COM_INTERFACE_ENTRY(IOleControl)
    COM_INTERFACE_ENTRY(IOleObject)
    COM_INTERFACE_ENTRY(IOleInPlaceActiveObject)
    COM_INTERFACE_ENTRY(IOleInPlaceObjectWindowless)
    COM_INTERFACE_ENTRY(IOleInPlaceObject)
    COM_INTERFACE_ENTRY2(IOleWindow, IOleInPlaceObjectWindowless)
    COM_INTERFACE_ENTRY(IViewObjectEx)
    COM_INTERFACE_ENTRY(IViewObject2)
    COM_INTERFACE_ENTRY(IViewObject)
    COM_INTERFACE_ENTRY2(IPersist, IPersistStreamInit)
    COM_INTERFACE_ENTRY(IPersistStreamInit)
    COM_INTERFACE_ENTRY(IPersistStorage)
    COM_INTERFACE_ENTRY(IPersistPropertyBag)
    COM_INTERFACE_ENTRY(ISpecifyPropertyPages)
    COM_INTERFACE_ENTRY(IPerPropertyBrowsing)
    COM_INTERFACE_ENTRY(IConnectionPointContainer)
    END_COM_MAP()

    BEGIN_PROP_MAP(Gauge)
    PROP_PAGE(page_id)
    PROP_PAGE(CLSID_CPicturePropPage)
    PROP_PAGE(CLSID_CColorPropPage)
    PROP_ENTRY_TYPE("Picture", picture, CLSID_CPicturePropPage, VT_DISPATCH)
    PROP_ENTRY_TYPE("MouseIcon", mouse_icon, CLSID_CPicturePropPage,
                    VT_DISPATCH)
    PROP_ENTRY_TYPE("BackColor", DISPID_BACKCOLOR, CLSID_CColorPropPage, VT_I4)
    PROP_ENTRY_TYPE("ForeColor", DISPID_FORECOLOR, CLSID_CColorPropPage, VT_I4)
    END_PROP_MAP()

    BEGIN_CONNECTION_POINT_MAP(Gauge)
    CONNECTION_POINT_ENTRY(IID_IPropertyNotifySink)
    CONNECTION_POINT_ENTRY(events_id)
    END_CONNECTION_POINT_MAP()

    BEGIN_MSG_MAP(Gauge)
    MESSAGE_HANDLER(WM_CREATE, OnCreate)
    MESSAGE_HANDLER(WM_SETCURSOR, OnSetCursor)
    MESSAGE_HANDLER(WM_CAPTURECHANGED, OnCaptureChanged)
    MESSAGE_RANGE_HANDLER(WM_MOUSEMOVE, WM_MBUTTONDBLCLK, OnMouse)
    MESSAGE_RANGE_HANDLER(WM_KEYDOWN, WM_SYSCHAR, OnKey)
    CHAIN_MSG_MAP(ATL::CComControl<Gauge>)
    DEFAULT_REFLECTION_HANDLER()
    END_MSG_MAP()

    HRESULT OnDraw(ATL_DRAWINFO& draw);

    STDMETHOD(GetTypeInfoCount)(UINT* count) override;
    STDMETHOD(GetTypeInfo)(UINT index, LCID locale, ITypeInfo** info) override;
    STDMETHOD(GetIDsOfNames)(REFIID iid, LPOLESTR* names, UINT count,
                             LCID locale, DISPID* ids) override;
    STDMETHOD(Invoke)(DISPID member, REFIID iid, LCID locale, WORD flags,
                      DISPPARAMS* args, VARIANT* result, EXCEPINFO* error,
                      UINT* bad_arg) override;
    STDMETHOD(GetClassInfo)(ITypeInfo** info) override;
    STDMETHOD(GetGUID)(DWORD kind, GUID* result) override;
    STDMETHOD(GetClassID)(CLSID* id) override;
    STDMETHOD(IsDirty)() override;
    STDMETHOD(InitNew)() override;
    STDMETHOD(Load)(IStream* stream) override;
    STDMETHOD(Save)(IStream* stream, BOOL clear_dirty) override;
    STDMETHOD(GetSizeMax)(ULARGE_INTEGER* size) override;
    STDMETHOD(Load)(IPropertyBag* bag, IErrorLog* log) override;
    STDMETHOD(Save)(IPropertyBag* bag, BOOL clear_dirty,
                    BOOL save_all) override;

private:
    HRESULT GetProperty(DISPID member, VARIANT& result);
    HRESULT SetProperty(DISPID member, LCID locale, VARIANT& input);
    HRESULT SetNumber(DISPID member, short input);
    HRESULT SetRange(DISPID member, LONG input);
    static bool IsMouseIcon(IPictureDisp* image);
    HRESULT SetPicture(DISPID member, const VARIANT& input);
    HRESULT CallMethod(DISPID member);
    void PropertyChanged(DISPID member);
    void FireEvent(DISPID member, VARIANT* args = nullptr, UINT count = 0);
    void SetState(const GaugeState& state, SIZEL extent);
    void FitToPicture();
    LRESULT OnCreate(UINT, WPARAM, LPARAM, BOOL& handled);
    LRESULT OnSetCursor(UINT, WPARAM, LPARAM details, BOOL& handled);
    LRESULT OnCaptureChanged(UINT, WPARAM, LPARAM, BOOL& handled);
    LRESULT OnMouse(UINT message, WPARAM state, LPARAM position, BOOL& handled);
    LRESULT OnKey(UINT message, WPARAM key, LPARAM details, BOOL& handled);

    GaugeState state_;
    short pressed_buttons_ = 0;
    bool double_click_ = false;
};

}  // namespace wfc::gauge
