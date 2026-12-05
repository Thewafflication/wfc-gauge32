#include "gauge.hpp"

#include <windowsx.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <numbers>

namespace wfc::gauge {
namespace {

constexpr short left_button = 1;
constexpr short right_button = 2;
constexpr short middle_button = 4;

void Fill(HDC dc, const RECT& rect, COLORREF color) {
    SetDCBrushColor(dc, color);
    FillRect(dc, &rect, static_cast<HBRUSH>(GetStockObject(DC_BRUSH)));
}

void RenderPicture(HDC dc, const RECT& bounds, IPictureDisp* face) {
    ATL::CComQIPtr<IPicture> image(face);
    LONG width = 0;
    LONG height = 0;
    if (image && SUCCEEDED(image->get_Width(&width)) && width > 0 &&
        SUCCEEDED(image->get_Height(&height)) && height > 0) {
        image->Render(dc, bounds.left, bounds.top, bounds.right - bounds.left,
                      bounds.bottom - bounds.top, 0, height, width, -height,
                      &bounds);
    }
}

void DrawNeedle(HDC dc, const RECT& area, double fraction,
                const GaugeState& state, COLORREF color) {
    const LONG half_width = (area.right - area.left - 1) / 2;
    const LONG height = area.bottom - area.top - 1;
    const bool semicircle = state.shape == 2;
    const LONG half_height = semicircle ? height : height / 2;
    const LONG radius = std::min(half_width, half_height);
    if (radius < 1) {
        return;
    }
    const LONG x = area.left + half_width;
    const LONG y = semicircle ? area.bottom - 1 : area.top + half_height;
    constexpr double pi = std::numbers::pi_v<double>;
    const double angle =
        semicircle ? pi * (1.0 - fraction) : pi * (0.5 - 2.0 * fraction);
    const LONG end_x = x + std::lround(radius * std::cos(angle));
    const LONG end_y = y - std::lround(radius * std::sin(angle));

    const HPEN pen =
        CreatePen(PS_SOLID, std::min<int>(state.needle, radius), color);
    if (pen) {
        const HGDIOBJ previous = SelectObject(dc, pen);
        MoveToEx(dc, x, y, nullptr);
        LineTo(dc, end_x, end_y);
        SelectObject(dc, previous);
        DeleteObject(pen);
    }
}

short ShiftState(bool shift, bool control) {
    return static_cast<short>((shift ? 1 : 0) | (control ? 2 : 0) |
                              (GetKeyState(VK_MENU) < 0 ? 4 : 0));
}

struct MouseMessage {
    short button;
    DISPID event;
    bool double_click = false;
};

MouseMessage DecodeMouse(UINT message, WPARAM keys) {
    switch (message) {
        case WM_LBUTTONDOWN:
            return {left_button, DISPID_MOUSEDOWN};
        case WM_LBUTTONUP:
            return {left_button, DISPID_MOUSEUP};
        case WM_LBUTTONDBLCLK:
            return {left_button, DISPID_MOUSEDOWN, true};
        case WM_RBUTTONDOWN:
            return {right_button, DISPID_MOUSEDOWN};
        case WM_RBUTTONUP:
            return {right_button, DISPID_MOUSEUP};
        case WM_MBUTTONDOWN:
            return {middle_button, DISPID_MOUSEDOWN};
        case WM_MBUTTONUP:
            return {middle_button, DISPID_MOUSEUP};
        default:
            return {
                static_cast<short>(((keys & MK_LBUTTON) ? left_button : 0) |
                                   ((keys & MK_RBUTTON) ? right_button : 0) |
                                   ((keys & MK_MBUTTON) ? middle_button : 0)),
                DISPID_MOUSEMOVE};
    }
}

HCURSOR GaugeCursor(const GaugeState& state) {
    if (state.pointer == 99) {
        ATL::CComQIPtr<IPicture> image(state.cursor);
        OLE_HANDLE handle = 0;
        short type = PICTYPE_UNINITIALIZED;
        if (image && SUCCEEDED(image->get_Type(&type)) &&
            type == PICTYPE_ICON && SUCCEEDED(image->get_Handle(&handle))) {
            return static_cast<HCURSOR>(ULongToHandle(handle));
        }
        return nullptr;
    }
    const std::array<PCWSTR, 16> cursors{
        nullptr,      IDC_ARROW,       IDC_CROSS,    IDC_IBEAM,
        IDC_ARROW,    IDC_SIZEALL,     IDC_SIZENESW, IDC_SIZENS,
        IDC_SIZENWSE, IDC_SIZEWE,      IDC_UPARROW,  IDC_WAIT,
        IDC_NO,       IDC_APPSTARTING, IDC_HELP,     IDC_SIZEALL};
    return state.pointer == 0
               ? nullptr
               : LoadCursorW(nullptr,
                             cursors[static_cast<size_t>(state.pointer)]);
}

}  // namespace

HRESULT Gauge::OnDraw(ATL_DRAWINFO& draw) {
    const RECTL& bounds = *draw.prcBounds;
    const RECT rect{bounds.left, bounds.top, bounds.right, bounds.bottom};
    if (IsRectEmpty(&rect)) {
        return S_OK;
    }
    COLORREF background = RGB(255, 255, 255);
    COLORREF foreground = RGB(0, 0, 0);
    OleTranslateColor(state_.background, nullptr, &background);
    OleTranslateColor(state_.foreground, nullptr, &foreground);

    const HDC dc = draw.hdcDraw;
    const int saved = SaveDC(dc);
    if (saved == 0) {
        return E_FAIL;
    }
    IntersectClipRect(dc, rect.left, rect.top, rect.right, rect.bottom);
    Fill(dc, rect, background);
    RenderPicture(dc, rect, state_.face);

    const RECT inner{rect.left + state_.left, rect.top + state_.top,
                     rect.right - state_.right, rect.bottom - state_.bottom};
    if (!IsRectEmpty(&inner)) {
        const double fraction =
            static_cast<double>(state_.current - state_.min) /
            (state_.max - state_.min);
        if (state_.shape < 2) {
            RECT bar = inner;
            if (state_.shape == 0) {
                bar.right =
                    bar.left + std::lround((bar.right - bar.left) * fraction);
            } else {
                bar.top =
                    bar.bottom - std::lround((bar.bottom - bar.top) * fraction);
            }
            Fill(dc, bar, foreground);
        } else {
            IntersectClipRect(dc, inner.left, inner.top, inner.right,
                              inner.bottom);
            DrawNeedle(dc, inner, fraction, state_, foreground);
        }
    }
    RestoreDC(dc, saved);
    return S_OK;
}

void Gauge::FitToPicture() {
    if (!state_.auto_size || !m_hWnd) {
        return;
    }
    ATL::CComQIPtr<IPicture> image(state_.face);
    SIZEL size{};
    if (image && SUCCEEDED(image->get_Width(&size.cx)) && size.cx > 0 &&
        SUCCEEDED(image->get_Height(&size.cy)) && size.cy > 0 &&
        (size.cx != m_sizeExtent.cx || size.cy != m_sizeExtent.cy)) {
        IOleObjectImpl<Gauge>::SetExtent(DVASPECT_CONTENT, &size);
    }
}

LRESULT Gauge::OnCreate(UINT, WPARAM, LPARAM, BOOL& handled) {
    EnableWindow(state_.enabled);
    FitToPicture();
    handled = FALSE;
    return 0;
}

LRESULT Gauge::OnSetCursor(UINT, WPARAM, LPARAM details, BOOL& handled) {
    if (LOWORD(details) == HTCLIENT) {
        const HCURSOR cursor = GaugeCursor(state_);
        if (cursor) {
            ::SetCursor(cursor);
            return TRUE;
        }
    }
    handled = FALSE;
    return FALSE;
}

LRESULT Gauge::OnCaptureChanged(UINT, WPARAM, LPARAM, BOOL& handled) {
    pressed_buttons_ = 0;
    double_click_ = false;
    handled = FALSE;
    return 0;
}

LRESULT Gauge::OnMouse(UINT message, WPARAM keys, LPARAM position,
                       BOOL& handled) {
    const auto input = DecodeMouse(message, keys);
    if (!state_.enabled ||
        (message != WM_MOUSEMOVE && input.event == DISPID_MOUSEMOVE)) {
        handled = FALSE;
        return 0;
    }
    const POINT point{GET_X_LPARAM(position), GET_Y_LPARAM(position)};
    const bool left = input.button == left_button;
    const bool was_pressed = (pressed_buttons_ & input.button) != 0;
    if (input.event == DISPID_MOUSEDOWN) {
        pressed_buttons_ = static_cast<short>(pressed_buttons_ | input.button);
        if (left) {
            double_click_ = input.double_click;
            SetFocus();
        }
        SetCapture();
    }

    const short shift =
        ShiftState((keys & MK_SHIFT) != 0, (keys & MK_CONTROL) != 0);
    VARIANT args[4]{};
    args[0].vt = VT_I4;
    args[0].lVal = point.y;
    args[1].vt = VT_I4;
    args[1].lVal = point.x;
    args[2].vt = VT_I2;
    args[2].iVal = shift;
    args[3].vt = VT_I2;
    args[3].iVal = input.button;
    FireEvent(input.event, args, 4);
    if (input.double_click) {
        FireEvent(DISPID_DBLCLICK);
    }

    if (input.event == DISPID_MOUSEUP) {
        RECT client{};
        if (left && was_pressed && !double_click_ && GetClientRect(&client) &&
            PtInRect(&client, point)) {
            FireEvent(DISPID_CLICK);
        }
        pressed_buttons_ = static_cast<short>(pressed_buttons_ & ~input.button);
        if (pressed_buttons_ == 0 && GetCapture() == m_hWnd) {
            ReleaseCapture();
        }
    }
    return 0;
}

LRESULT Gauge::OnKey(UINT message, WPARAM key, LPARAM details, BOOL& handled) {
    if (!state_.enabled) {
        handled = FALSE;
        return 0;
    }
    const bool character = message == WM_CHAR || message == WM_SYSCHAR;
    const bool released = message == WM_KEYUP || message == WM_SYSKEYUP;
    const DISPID event = character ? DISPID_KEYPRESS
                                   : (released ? DISPID_KEYUP : DISPID_KEYDOWN);
    short code = static_cast<short>(key);
    VARIANT args[2]{};
    args[0].vt = VT_I2;
    args[0].iVal =
        ShiftState(GetKeyState(VK_SHIFT) < 0, GetKeyState(VK_CONTROL) < 0);
    args[1].vt = VT_I2 | VT_BYREF;
    args[1].piVal = &code;
    FireEvent(event, character ? args + 1 : args, character ? 1u : 2u);
    return code == 0 ? 0
                     : DefWindowProc(message, static_cast<unsigned short>(code),
                                     details);
}

}  // namespace wfc::gauge
