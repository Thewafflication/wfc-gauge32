#include "demo-resource.h"
#include "gauge.hpp"

#include <atlhost.h>

#include <algorithm>
#include <array>
#include <cwchar>
#include <filesystem>
#include <string_view>

namespace {

using namespace wfc::gauge;

class DemoModule : public ATL::CAtlExeModuleT<DemoModule> {};
DemoModule demo_module;

constexpr UINT_PTR animation_timer = 1;
constexpr WORD pause_button = 100;
constexpr WORD clock_button = 101;
constexpr COLORREF canvas = RGB(241, 245, 251);
constexpr COLORREF ink = RGB(24, 40, 58);
constexpr COLORREF secondary = RGB(69, 88, 108);

enum Channel : std::size_t { timer_bar, timer_dial, mouse, keyboard };

struct Face {
    int bitmap;
    LONG width;
    LONG height;
    RECT insets;
};

struct GaugeSpec {
    const wchar_t* title;
    const wchar_t* hint;
    LONG shape;
    LONG limit;
    COLORREF color;
    Face face;
};

constexpr Face circular_face{IDB_PERCENT, 224, 224, {20, 20, 20, 20}};
constexpr std::array specs{
    GaugeSpec{L"Timer bar",
              L"Repeats every 6 seconds",
              0,
              100,
              RGB(27, 112, 171),
              {IDB_LEVEL, 320, 96, {24, 16, 24, 49}}},
    GaugeSpec{L"Timer dial", L"Rises and falls over 12 seconds", 3, 100,
              RGB(179, 92, 24), circular_face},
    GaugeSpec{L"Tank level",
              L"Click or drag up and down",
              1,
              100,
              RGB(24, 130, 110),
              {IDB_TANK, 144, 180, {24, 26, 72, 22}}},
    GaugeSpec{L"Pressure",
              L"Click to focus. Use arrows, Home or End.",
              2,
              160,
              RGB(109, 75, 176),
              {IDB_PRESSURE, 300, 180, {18, 20, 18, 28}}}};

class DemoWindow;

class Events : public ATL::CComObjectRootEx<ATL::CComSingleThreadModel>,
               public IDispatch {
public:
    BEGIN_COM_MAP(Events)
    COM_INTERFACE_ENTRY(IDispatch)
    COM_INTERFACE_ENTRY_IID(events_id, IDispatch)
    END_COM_MAP()

    STDMETHOD(GetTypeInfoCount)(UINT* count) override {
        if (!count) {
            return E_POINTER;
        }
        *count = 0;
        return S_OK;
    }
    STDMETHOD(GetTypeInfo)(UINT, LCID, ITypeInfo**) override {
        return DISP_E_BADINDEX;
    }
    STDMETHOD(GetIDsOfNames)(REFIID, LPOLESTR*, UINT, LCID, DISPID*) override {
        return DISP_E_UNKNOWNNAME;
    }
    STDMETHOD(Invoke)(DISPID member, REFIID, LCID, WORD, DISPPARAMS* args,
                      VARIANT*, EXCEPINFO*, UINT*) override;

    DemoWindow* demo = nullptr;
    std::size_t channel = 0;
};

struct Card {
    RECT bounds{};
    RECT readout{};
    RECT insets{};
    HWND panel = nullptr;
    HWND control = nullptr;
    LONG reading = 0;
    DWORD cookie = 0;
    ATL::CComPtr<IDispatch> gauge;
    ATL::CComPtr<IUnknown> host;
    ATL::CComPtr<IConnectionPoint> connection;
};

void Fill(HDC dc, const RECT& area, COLORREF color) {
    SetDCBrushColor(dc, color);
    FillRect(dc, &area, static_cast<HBRUSH>(GetStockObject(DC_BRUSH)));
}

void Text(HDC dc, RECT area, const wchar_t* text, HFONT font, COLORREF color,
          UINT alignment = DT_LEFT) {
    const HGDIOBJ previous = SelectObject(dc, font);
    SetTextColor(dc, color);
    DrawTextW(dc, text, -1, &area,
              alignment | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    SelectObject(dc, previous);
}

HRESULT Put(IDispatch& gauge, DISPID member, LONG setting) {
    ATL::CComVariant input(setting);
    DISPID use = DISPID_PROPERTYPUT;
    DISPPARAMS args{&input, &use, 1, 1};
    return gauge.Invoke(member, IID_NULL, LOCALE_USER_DEFAULT,
                        DISPATCH_PROPERTYPUT, &args, nullptr, nullptr, nullptr);
}

HRESULT LoadFace(int resource, IPictureDisp** picture_out) {
    const auto bitmap = static_cast<HBITMAP>(
        LoadImageW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(resource),
                   IMAGE_BITMAP, 0, 0, LR_CREATEDIBSECTION));
    if (!bitmap) {
        return E_FAIL;
    }
    PICTDESC image{};
    image.cbSizeofstruct = sizeof(image);
    image.picType = PICTYPE_BITMAP;
    image.bmp.hbitmap = bitmap;
    const auto hr = OleCreatePictureIndirect(
        &image, IID_IPictureDisp, TRUE, reinterpret_cast<void**>(picture_out));
    if (FAILED(hr)) {
        DeleteObject(bitmap);
    }
    return hr;
}

HRESULT PutFace(IDispatch& gauge, int resource) {
    ATL::CComPtr<IPictureDisp> face;
    const auto hr = LoadFace(resource, &face);
    if (FAILED(hr)) {
        return hr;
    }
    ATL::CComVariant input(static_cast<IDispatch*>(face.p));
    DISPID named = DISPID_PROPERTYPUT;
    DISPPARAMS args{&input, &named, 1, 1};
    return gauge.Invoke(picture, IID_NULL, LOCALE_USER_DEFAULT,
                        DISPATCH_PROPERTYPUTREF, &args, nullptr, nullptr,
                        nullptr);
}

bool ReadValue(IDispatch& gauge, LONG& reading) {
    ATL::CComVariant result;
    DISPPARAMS args{};
    const HRESULT hr =
        gauge.Invoke(value, IID_NULL, LOCALE_USER_DEFAULT, DISPATCH_PROPERTYGET,
                     &args, &result, nullptr, nullptr);
    if (FAILED(hr) || result.vt != VT_I2) {
        return false;
    }
    reading = result.iVal;
    return true;
}

class DemoWindow {
public:
    explicit DemoWindow(IClassFactory& class_factory)
        : factory_(class_factory) {}
    ~DemoWindow() {
        if (window_ && IsWindow(window_)) {
            DestroyWindow(window_);
        }
        for (const auto font : {title_font_, label_font_, body_font_}) {
            if (font) {
                DeleteObject(font);
            }
        }
    }

    bool Open(HINSTANCE instance, int show, bool self_test);
    bool SelfTest();
    LRESULT Handle(HWND window, UINT message, WPARAM arg, LPARAM data);
    bool HandleTab(const MSG& message);
    void OnEvent(std::size_t channel, DISPID member, const DISPPARAMS& args);

private:
    bool Attach(std::size_t index);
    void Disconnect();
    void Layout();
    void Paint();
    void Tick(bool force = false);
    void ToggleTimer();
    void ToggleClock();

    IClassFactory& factory_;
    HWND window_ = nullptr;
    HWND pause_ = nullptr;
    HWND clock_button_ = nullptr;
    HFONT title_font_ = nullptr;
    HFONT label_font_ = nullptr;
    HFONT body_font_ = nullptr;
    ULONGLONG started_ = 0;
    ULONGLONG paused_at_ = 0;
    bool paused_ = false;
    bool clock_mode_ = false;
    std::array<Card, specs.size()> cards_;
};

LRESULT CALLBACK WindowProc(HWND window, UINT message, WPARAM arg,
                            LPARAM data) {
    if (message == WM_NCCREATE) {
        const auto* create = reinterpret_cast<const CREATESTRUCTW*>(data);
        SetWindowLongPtrW(window, GWLP_USERDATA,
                          reinterpret_cast<LONG_PTR>(create->lpCreateParams));
    }
    auto* demo =
        reinterpret_cast<DemoWindow*>(GetWindowLongPtrW(window, GWLP_USERDATA));
    if (demo) {
        return demo->Handle(window, message, arg, data);
    }
    return DefWindowProcW(window, message, arg, data);
}

HFONT MakeFont(int points, int weight, UINT dpi) {
    return CreateFontW(-MulDiv(points, static_cast<int>(dpi), 72), 0, 0, 0,
                       weight, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                       OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                       CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI");
}

bool DemoWindow::Open(HINSTANCE instance, int show, bool self_test) {
    WNDCLASSW type{};
    type.lpfnWndProc = WindowProc;
    type.hInstance = instance;
    type.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    type.hIcon = LoadIconW(nullptr, IDI_APPLICATION);
    type.lpszClassName = L"WFC.Gauge32Demo";
    if (!RegisterClassW(&type)) {
        return false;
    }

    const auto dpi = GetDpiForSystem();
    RECT frame{0, 0, MulDiv(820, static_cast<int>(dpi), 96),
               MulDiv(680, static_cast<int>(dpi), 96)};
    constexpr DWORD window_style = WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN;
    AdjustWindowRectExForDpi(&frame, window_style, FALSE, 0, dpi);

    // Complete the host setup after CreateWindow supplies a valid HWND.
    window_ = CreateWindowExW(
        0, type.lpszClassName, L"Gauge32 Demo", window_style, CW_USEDEFAULT,
        CW_USEDEFAULT, frame.right - frame.left, frame.bottom - frame.top,
        nullptr, nullptr, instance, this);
    if (!window_) {
        return false;
    }
    const UINT window_dpi = GetDpiForWindow(window_);
    title_font_ = MakeFont(22, FW_SEMIBOLD, window_dpi);
    label_font_ = MakeFont(12, FW_SEMIBOLD, window_dpi);
    body_font_ = MakeFont(10, FW_NORMAL, window_dpi);
    pause_ = CreateWindowExW(0, L"BUTTON", L"Pause timer",
                             WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON, 0, 0, 0, 0,
                             window_, reinterpret_cast<HMENU>(pause_button),
                             instance, nullptr);
    clock_button_ = CreateWindowExW(
        0, L"BUTTON", L"Show clock", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON, 0,
        0, 0, 0, window_, reinterpret_cast<HMENU>(clock_button), instance,
        nullptr);
    if (!title_font_ || !label_font_ || !body_font_ || !pause_ ||
        !clock_button_) {
        return false;
    }
    SendMessageW(pause_, WM_SETFONT, reinterpret_cast<WPARAM>(body_font_),
                 FALSE);
    SendMessageW(clock_button_, WM_SETFONT,
                 reinterpret_cast<WPARAM>(body_font_), FALSE);
    for (std::size_t i = 0; i < cards_.size(); ++i) {
        if (!Attach(i)) {
            return false;
        }
    }

    Layout();
    started_ = GetTickCount64();
    if (!SetTimer(window_, animation_timer, 30, nullptr)) {
        return false;
    }
    if (!self_test) {
        ShowWindow(window_, show);
        SetFocus(cards_[keyboard].control);
    }
    return true;
}

bool DemoWindow::Attach(std::size_t index) {
    auto& card = cards_[index];
    card.panel = CreateWindowExW(0, L"STATIC", L"", WS_CHILD | WS_VISIBLE, 0, 0,
                                 20, 20, window_, nullptr, nullptr, nullptr);
    if (!card.panel ||
        FAILED(factory_.CreateInstance(nullptr, IID_PPV_ARGS(&card.gauge)))) {
        return false;
    }
    const auto& spec = specs[index];
    if (FAILED(Put(*card.gauge, style, spec.shape)) ||
        FAILED(Put(*card.gauge, maximum, spec.limit)) ||
        FAILED(PutFace(*card.gauge, spec.face.bitmap)) ||
        FAILED(Put(*card.gauge, DISPID_FORECOLOR,
                   static_cast<LONG>(spec.color))) ||
        FAILED(Put(*card.gauge, needle_width, 4)) ||
        FAILED(ATL::AtlAxAttachControl(card.gauge, card.panel, &card.host))) {
        return false;
    }
    ATL::CComQIPtr<IOleWindow> hosted(card.gauge);
    ATL::CComQIPtr<IConnectionPointContainer> points(card.gauge);
    if (!hosted || FAILED(hosted->GetWindow(&card.control)) || !card.control ||
        !points ||
        FAILED(points->FindConnectionPoint(events_id, &card.connection))) {
        return false;
    }
    ATL::CComObject<Events>* sink = nullptr;
    if (FAILED(ATL::CComObject<Events>::CreateInstance(&sink))) {
        return false;
    }
    const ATL::CComPtr<IDispatch> dispatch(sink);
    sink->demo = this;
    sink->channel = index;
    return SUCCEEDED(card.connection->Advise(dispatch, &card.cookie));
}

void DemoWindow::Disconnect() {
    for (auto& card : cards_) {
        if (card.connection && card.cookie) {
            card.connection->Unadvise(card.cookie);
            card.cookie = 0;
        }
    }
}

void DemoWindow::Layout() {
    if (!pause_ || !cards_.back().panel) {
        return;
    }
    const auto dpi = static_cast<int>(GetDpiForWindow(window_));
    const auto px = [dpi](int size) {
        return MulDiv(size, dpi, 96);
    };
    RECT client{};
    GetClientRect(window_, &client);
    const int margin = px(24);
    const int gap = px(16);
    const int top = px(76);
    const int width = (client.right - 2 * margin - gap) / 2;
    const int height = (client.bottom - top - margin - gap) / 2;
    if (width < px(100) || height < px(100)) {
        return;
    }
    MoveWindow(pause_, client.right - margin - px(110), px(23), px(110), px(31),
               TRUE);
    MoveWindow(clock_button_, client.right - margin - px(230), px(23), px(110),
               px(31), TRUE);
    for (std::size_t i = 0; i < cards_.size(); ++i) {
        auto& card = cards_[i];
        const int x = margin + static_cast<int>(i % 2) * (width + gap);
        const int y = top + static_cast<int>(i / 2) * (height + gap);
        card.bounds = {x, y, x + width, y + height};
        card.readout = {x + width - px(82), y + px(10), x + width - px(14),
                        y + px(36)};
        const auto& face = specs[i].face;
        const int available_width = width - px(28);
        const int available_height = height - px(76);
        const int face_width = std::min(
            available_width, MulDiv(available_height, face.width, face.height));
        const int face_height = MulDiv(face_width, face.height, face.width);
        card.insets = {MulDiv(face.insets.left, face_width, face.width),
                       MulDiv(face.insets.top, face_height, face.height),
                       MulDiv(face.insets.right, face_width, face.width),
                       MulDiv(face.insets.bottom, face_height, face.height)};
        Put(*card.gauge, inner_left, card.insets.left);
        Put(*card.gauge, inner_top, card.insets.top);
        Put(*card.gauge, inner_right, card.insets.right);
        Put(*card.gauge, inner_bottom, card.insets.bottom);
        MoveWindow(card.panel, x + (width - face_width) / 2,
                   y + px(42) + (available_height - face_height) / 2,
                   face_width, face_height, TRUE);
    }
    InvalidateRect(window_, nullptr, FALSE);
}

void DemoWindow::Paint() {
    PAINTSTRUCT paint{};
    const HDC dc = BeginPaint(window_, &paint);
    Fill(dc, paint.rcPaint, canvas);
    if (body_font_) {
        const auto dpi = static_cast<int>(GetDpiForWindow(window_));
        const auto px = [dpi](int size) {
            return MulDiv(size, dpi, 96);
        };
        SetBkMode(dc, TRANSPARENT);
        Text(dc, {px(24), px(16), px(430), px(63)}, L"Gauge32 Demo",
             title_font_, ink);
        for (std::size_t i = 0; i < cards_.size(); ++i) {
            const auto& card = cards_[i];
            const auto& spec = specs[i];
            const bool clock_face = i == timer_dial && clock_mode_;
            Fill(dc, card.bounds, RGB(255, 255, 255));
            const auto& box = card.bounds;
            Text(dc,
                 {box.left + px(14), box.top + px(10), card.readout.left,
                  box.top + px(36)},
                 clock_face ? L"Wall clock" : spec.title, label_font_, ink);
            wchar_t reading[12]{};
            const auto* format = clock_face      ? L"%02ld s"
                                 : i == keyboard ? L"%ld psi"
                                                 : L"%ld%%";
            swprintf_s(reading, 12, format, card.reading);
            Text(dc, card.readout, reading, label_font_, spec.color, DT_RIGHT);
            Text(dc,
                 {box.left + px(14), box.bottom - px(33), box.right - px(14),
                  box.bottom - px(7)},
                 clock_face ? L"Second hand from local time" : spec.hint,
                 body_font_, secondary);
        }
    }
    EndPaint(window_, &paint);
}

void DemoWindow::Tick(bool force) {
    if ((paused_ && !force) || !cards_.back().gauge) {
        return;
    }
    const ULONGLONG elapsed =
        (paused_ ? paused_at_ : GetTickCount64()) - started_;
    const auto bar = static_cast<LONG>(elapsed % 6000 / 60);
    const auto phase = static_cast<LONG>(elapsed % 12000 / 60);
    LONG dial = phase <= 100 ? phase : 200 - phase;
    if (clock_mode_) {
        SYSTEMTIME local{};
        GetLocalTime(&local);
        dial = local.wSecond;
    }
    if (bar != cards_[timer_bar].reading) {
        Put(*cards_[timer_bar].gauge, value, bar);
    }
    if (dial != cards_[timer_dial].reading) {
        Put(*cards_[timer_dial].gauge, value, dial);
    }
}

void DemoWindow::ToggleTimer() {
    const ULONGLONG now = GetTickCount64();
    if (paused_) {
        started_ += now - paused_at_;
        SetWindowTextW(pause_, L"Pause timer");
    } else {
        paused_at_ = now;
        SetWindowTextW(pause_, L"Resume timer");
    }
    paused_ = !paused_;
}

void DemoWindow::ToggleClock() {
    auto& card = cards_[timer_dial];
    const bool show_clock = !clock_mode_;
    if (FAILED(PutFace(*card.gauge, show_clock ? IDB_CLOCK_SECONDS
                                               : circular_face.bitmap)) ||
        FAILED(Put(*card.gauge, maximum, show_clock ? 60 : 100))) {
        return;
    }
    clock_mode_ = show_clock;
    SetWindowTextW(clock_button_, show_clock ? L"Show timer" : L"Show clock");
    Tick(true);
    InvalidateRect(window_, &card.bounds, FALSE);
}

void DemoWindow::OnEvent(std::size_t channel, DISPID member,
                         const DISPPARAMS& args) {
    auto& card = cards_[channel];
    if (member == change_event) {
        if (ReadValue(*card.gauge, card.reading)) {
            InvalidateRect(window_, &card.readout, FALSE);
        }
        return;
    }
    if (channel == mouse && args.cArgs == 4 &&
        (member == DISPID_MOUSEDOWN || member == DISPID_MOUSEMOVE) &&
        args.rgvarg[0].vt == VT_I4 && args.rgvarg[3].vt == VT_I2 &&
        (args.rgvarg[3].iVal & 1) != 0) {
        RECT client{};
        if (GetClientRect(card.control, &client)) {
            const LONG height =
                client.bottom - card.insets.top - card.insets.bottom - 1;
            if (height > 0) {
                const LONG position = std::clamp(
                    args.rgvarg[0].lVal - card.insets.top, 0L, height);
                Put(*card.gauge, value, 100 - MulDiv(position, 100, height));
            }
        }
    } else if (channel == keyboard && member == DISPID_KEYDOWN &&
               args.cArgs == 2 && args.rgvarg[1].vt == (VT_BYREF | VT_I2) &&
               args.rgvarg[1].piVal) {
        LONG next = card.reading;
        switch (*args.rgvarg[1].piVal) {
            case VK_UP:
            case VK_RIGHT:
                next += 5;
                break;
            case VK_DOWN:
            case VK_LEFT:
                next -= 5;
                break;
            case VK_HOME:
                next = 0;
                break;
            case VK_END:
                next = specs[keyboard].limit;
                break;
            default:
                return;
        }
        Put(*card.gauge, value, std::clamp(next, 0L, specs[keyboard].limit));
        *args.rgvarg[1].piVal = 0;
    }
}

STDMETHODIMP Events::Invoke(DISPID member, REFIID, LCID, WORD, DISPPARAMS* args,
                            VARIANT*, EXCEPINFO*, UINT*) {
    if (demo && args) {
        demo->OnEvent(channel, member, *args);
    }
    return S_OK;
}

LRESULT DemoWindow::Handle(HWND window, UINT message, WPARAM arg, LPARAM data) {
    switch (message) {
        case WM_NCCREATE:
            window_ = window;
            break;
        case WM_GETMINMAXINFO: {
            auto* limits = reinterpret_cast<MINMAXINFO*>(data);
            const auto dpi = static_cast<int>(GetDpiForWindow(window_));
            limits->ptMinTrackSize = {MulDiv(645, dpi, 96),
                                      MulDiv(460, dpi, 96)};
            return 0;
        }
        case WM_SIZE:
            Layout();
            return 0;
        case WM_PAINT:
            Paint();
            return 0;
        case WM_ERASEBKGND:
            return 1;
        case WM_COMMAND:
            if (LOWORD(arg) == clock_button) {
                ToggleClock();
                return 0;
            }
            if (LOWORD(arg) == pause_button) {
                ToggleTimer();
                return 0;
            }
            break;
        case WM_TIMER:
            if (arg == animation_timer) {
                Tick();
                return 0;
            }
            break;
        case WM_DESTROY:
            KillTimer(window_, animation_timer);
            Disconnect();
            PostQuitMessage(0);
            return 0;
        case WM_NCDESTROY:
            window_ = nullptr;
            SetWindowLongPtrW(window, GWLP_USERDATA, 0);
            break;
    }
    return DefWindowProcW(window, message, arg, data);
}

bool DemoWindow::HandleTab(const MSG& message) {
    if (message.message != WM_KEYDOWN || message.wParam != VK_TAB) {
        return false;
    }
    const std::array focus{pause_, clock_button_, cards_[keyboard].control};
    const auto current = std::find(focus.begin(), focus.end(), GetFocus());
    if (current == focus.end()) {
        SetFocus(focus.front());
    } else {
        const auto index = static_cast<std::size_t>(current - focus.begin());
        const auto step = GetKeyState(VK_SHIFT) < 0 ? focus.size() - 1 : 1;
        SetFocus(focus[(index + step) % focus.size()]);
    }
    return true;
}

bool DemoWindow::SelfTest() {
    const auto deadline = GetTickCount64() + 1500;
    while ((!cards_[timer_bar].reading || !cards_[timer_dial].reading) &&
           GetTickCount64() < deadline) {
        MSG msg{};
        if (PeekMessageW(&msg, window_, WM_TIMER, WM_TIMER, PM_REMOVE)) {
            DispatchMessageW(&msg);
        } else {
            MsgWaitForMultipleObjects(0, nullptr, FALSE, 30, QS_TIMER);
        }
    }
    const LONG bar = cards_[timer_bar].reading;
    const LONG dial = cards_[timer_dial].reading;
    SendMessageW(window_, WM_COMMAND, pause_button, 0);
    SendMessageW(window_, WM_TIMER, animation_timer, 0);
    if (!bar || !dial || !paused_ || cards_[timer_bar].reading != bar ||
        cards_[timer_dial].reading != dial) {
        return false;
    }
    SendMessageW(window_, WM_COMMAND, pause_button, 0);
    SendMessageW(window_, WM_COMMAND, clock_button, 0);
    if (!clock_mode_ || cards_[timer_dial].reading < 0 ||
        cards_[timer_dial].reading > 59) {
        return false;
    }
    SendMessageW(window_, WM_COMMAND, clock_button, 0);
    if (clock_mode_) {
        return false;
    }
    for (const auto extra : {IDB_CLOCK_HOURS, IDB_THERMOMETER}) {
        ATL::CComPtr<IPictureDisp> face;
        if (FAILED(LoadFace(extra, &face))) {
            return false;
        }
    }

    RECT client{};
    if (!GetClientRect(cards_[mouse].control, &client) || client.bottom < 20) {
        return false;
    }
    const auto mouse_window = cards_[mouse].control;
    SendMessageW(mouse_window, WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(12, 0));
    const LONG clicked = cards_[mouse].reading;
    SendMessageW(mouse_window, WM_MOUSEMOVE, MK_LBUTTON,
                 MAKELPARAM(12, client.bottom - 1));
    SendMessageW(mouse_window, WM_LBUTTONUP, 0,
                 MAKELPARAM(12, client.bottom - 1));
    const auto key_window = cards_[keyboard].control;
    SendMessageW(key_window, WM_KEYDOWN, VK_RIGHT, 0);
    const LONG stepped = cards_[keyboard].reading;
    SendMessageW(key_window, WM_KEYDOWN, VK_END, 0);
    const LONG ended = cards_[keyboard].reading;
    SendMessageW(key_window, WM_KEYDOWN, VK_HOME, 0);
    return !paused_ && clicked == 100 && cards_[mouse].reading == 0 &&
           stepped == 5 && ended == specs[keyboard].limit &&
           cards_[keyboard].reading == 0;
}

int Run(HINSTANCE instance, int show, bool self_test) {
    std::array<wchar_t, 32768> file{};
    const auto length = GetModuleFileNameW(nullptr, file.data(),
                                           static_cast<DWORD>(file.size()));
    if (!length || length >= file.size()) {
        return 1;
    }
    auto path =
        std::filesystem::path(file.data()).replace_filename(L"gauge32.ocx");
    const HMODULE module = LoadLibraryExW(
        path.c_str(), nullptr,
        LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR | LOAD_LIBRARY_SEARCH_DEFAULT_DIRS);
    if (!module) {
        return 1;
    }
    int result = 1;
    {
        using GetFactory = HRESULT(STDAPICALLTYPE*)(REFCLSID, REFIID, void**);
        const auto entry = reinterpret_cast<GetFactory>(
            GetProcAddress(module, "DllGetClassObject"));
        ATL::CComPtr<IClassFactory> factory;
        if (entry && SUCCEEDED(entry(class_id, IID_PPV_ARGS(&factory)))) {
            DemoWindow demo(*factory);
            if (demo.Open(instance, show, self_test)) {
                if (self_test) {
                    result = demo.SelfTest() ? 0 : 1;
                } else {
                    MSG message{};
                    BOOL next = FALSE;
                    while ((next = GetMessageW(&message, nullptr, 0, 0)) > 0) {
                        if (!demo.HandleTab(message)) {
                            TranslateMessage(&message);
                            DispatchMessageW(&message);
                        }
                    }
                    result = next == 0 ? static_cast<int>(message.wParam) : 1;
                }
            }
        }
    }
    FreeLibrary(module);
    return result;
}

}  // namespace

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR arguments, int show) {
    const bool self_test = std::wstring_view(arguments) == L"--self-test";
    int result = 1;
    if (SUCCEEDED(OleInitialize(nullptr))) {
        SetProcessDPIAware();
        result = Run(instance, show, self_test);
        OleUninitialize();
    }
    if (result != 0 && !self_test) {
        MessageBoxW(nullptr,
                    L"Cannot start the demo. Keep gauge32.ocx beside the app.",
                    L"Gauge32 Demo", MB_OK | MB_ICONERROR);
    }
    return result;
}
