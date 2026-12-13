#include <winsock2.h>
#include <ws2tcpip.h>
#include "Calendar.h"
#include "Accounts.h"
#include "Vault.h"
#include "TopBar.h"

namespace Field {
Visual emblem;
Axis zoom;
void mount();
int hit(int x, int y) { return x >= 32 && x <= 208 && y >= 17 && y <= 184; }
Widget widget{L"Field", 240, 200, false, mount, hit, [](int) { focusMode(); }, nullptr};
void mount() {
    widget.face = emblem = layer(widget.root);
    paint(emblem, 240, 200, [](Draw &d) { d.image(assets / L"Emblem.png", 0, 0, 240, 200); });
}
} // namespace Field
// Register placement once. A negative coordinate anchors to the right/bottom.
struct Placement {
    Widget &item;
    int x, y;
};
Placement layout[] = {{Calendar::widget, -20, 20},
                      {Accounts::widget, -20, -250},
                      {Vault::widget, -20, -20},
                      {Field::widget, 658, 434},
                      {TopBar::widget, 0, 0}};
Widget *pressed = nullptr;
int pressedAction = 0;
bool closing = false, secondary = false;
RECT work{};
constexpr auto layoutKey = LR"(Software\Porthex\Corpo\Layout)";
void savePosition(Widget &w, Widget::Position next) {
    if (trial || RegSetKeyValue(HKEY_CURRENT_USER, layoutKey, w.name, REG_BINARY, &next, sizeof(next)) ==
                     ERROR_SUCCESS)
        w.position = next;
    else
        MessageBeep(MB_ICONWARNING);
}
void constrain(RECT &r, const Widget &w) {
    LONG x = clamp(r.left, work.left, work.right - w.width);
    LONG y = clamp(r.top, work.top, work.bottom - w.height);
    r = {x, y, x + w.width, y + w.height};
}
constexpr UINT closeCards = 31, reflow = 32;
const wchar_t *className = L"Porthex.Corpo";
void focusMode() {
    quiet = !quiet;
    for (auto &position : layout) {
        auto &w = position.item;
        if (!w.collapsible)
            continue;
        if (!quiet && secondary)
            ShowWindow(w.hwnd, SW_SHOWNOACTIVATE);
        float v = quiet ? 0.f : 1.f;
        if (motion)
            ok(w.fade->SetOpacity(curve(1 - v, v, .18f).Get()));
        else
            ok(w.fade->SetOpacity(v));
    }
    if (quiet)
        SetTimer(Field::widget.hwnd, closeCards, 200, nullptr);
    else
        KillTimer(Field::widget.hwnd, closeCards);
}
void reflowWindows() {
    MONITORINFOEX mi = {sizeof(mi)};
    EnumDisplayMonitors(
        nullptr, nullptr,
        [](HMONITOR mon, HDC, LPRECT, LPARAM data) -> BOOL {
            MONITORINFOEX info = {sizeof(info)};
            GetMonitorInfo(mon, &info);
            auto &pick = *(MONITORINFOEX *)data;
            if (!(info.dwFlags & MONITORINFOF_PRIMARY) &&
                (!pick.szDevice[0] || wcscmp(info.szDevice, L"\\\\.\\DISPLAY2") == 0))
                pick = info;
            return TRUE;
        },
        (LPARAM)&mi);
    work = mi.rcWork;
    const auto &r = work;
    int width = r.right - r.left, height = r.bottom - r.top;
    secondary = width >= 900 && height >= 950;
    for (auto &pos : layout) {
        auto &w = pos.item;
        if (&w == &TopBar::widget)
            continue;
        if (!secondary) {
            ShowWindow(w.hwnd, SW_HIDE);
            continue;
        }
        int x = pos.x < 0 ? r.right + pos.x - w.width : r.left + pos.x;
        int y = pos.y < 0 ? r.bottom + pos.y - w.height : r.top + pos.y;
        if (&w == &Field::widget) {
            x = r.left + (width - 364) / 2 - w.width / 2;
            y = r.top + height / 2 - 82;
        }
        if (w.position.x >= 0 && w.position.y >= 0) {
            x = r.left + min<LONG>(w.position.x, width - w.width);
            y = r.top + min<LONG>(w.position.y, height - w.height);
        }
        UINT visibility = quiet && w.collapsible ? SWP_HIDEWINDOW : SWP_SHOWWINDOW;
        SetWindowPos(w.hwnd, HWND_BOTTOM, x, y, w.width, w.height, visibility | SWP_NOACTIVATE);
    }
    auto &top = TopBar::widget;
    int primary = GetSystemMetrics(SM_CXSCREEN);
    if (top.width != primary) {
        top.width = primary;
        TopBar::lastProfile = -1;
        TopBar::profile->SetOffsetX(float(primary / 2 - 105));
        TopBar::metrics->SetOffsetX(float(primary - 470));
        TopBar::drawProfile();
    }
    TopBar::place();
    commit();
}
void context(HWND h, Widget &w, LPARAM lp) {
    HMENU m = CreatePopupMenu();
    if (&w != &TopBar::widget)
        AppendMenu(m, MF_STRING, 6, w.position.unlocked ? L"&Lock widget" : L"&Unlock widget");
    AppendMenu(m, MF_STRING, 1, quiet ? L"Show widgets" : L"Focus mode");
    AppendMenu(m, MF_STRING, 2, L"Refresh AI accounts");
    if (&w == &Calendar::widget)
        AppendMenu(m, MF_STRING, 4, L"Refresh Google Calendar");
    if (&w == &Vault::widget)
        AppendMenu(m, MF_STRING, 5, L"Steam Library");
    AppendMenu(m, MF_SEPARATOR, 0, nullptr);
    AppendMenu(m, MF_STRING, 3, L"Exit Porthex");
    int id =
        TrackPopupMenu(m, TPM_RETURNCMD | TPM_RIGHTBUTTON, GET_X_LPARAM(lp), GET_Y_LPARAM(lp), 0, h, nullptr);
    DestroyMenu(m);
    if (id == 1)
        focusMode();
    if (id == 2)
        Accounts::feed.refresh();
    if (id == 3)
        PostQuitMessage(0);
    if (id == 4)
        Calendar::feed.refresh();
    if (id == 5)
        shell(L"steam://open/games");
    if (id == 6) {
        auto pos = w.position;
        pos.unlocked = !pos.unlocked;
        savePosition(w, pos);
    }
    commit();
}
LRESULT CALLBACK procedure(HWND h, UINT msg, WPARAM wp, LPARAM lp) try {
    if (msg == WM_NCCREATE)
        SetWindowLongPtr(h, GWLP_USERDATA, (LONG_PTR)((CREATESTRUCT *)lp)->lpCreateParams);
    auto w = (Widget *)GetWindowLongPtr(h, GWLP_USERDATA);
    if (msg == WM_CLOSE || (msg == WM_ENDSESSION && wp)) {
        PostQuitMessage(0);
        return 0;
    }
    if (msg == WM_ERASEBKGND)
        return 1;
    if (msg == WM_MOUSEACTIVATE)
        return MA_NOACTIVATE;
    if (!w || !w->face || closing)
        return DefWindowProc(h, msg, wp, lp);
    int x = GET_X_LPARAM(lp), y = GET_Y_LPARAM(lp);
    bool vault = w == &Vault::widget, field = w == &Field::widget, top = w == &TopBar::widget;
    if (top) {
        if (msg == TopBar::explorerReady) {
            TopBar::attach();
            return 0;
        }
        if (msg == TopBar::sampled) {
            TopBar::present();
            return 0;
        }
        if (msg == TopBar::barMessage) {
            if (wp == ABN_FULLSCREENAPP) {
                TopBar::full = lp != 0;
                TopBar::place();
            }
            if (wp == ABN_POSCHANGED && !TopBar::placing)
                TopBar::place();
            return 0;
        }
        if (msg == TopBar::trayMessage) {
            if (LOWORD(lp) == WM_LBUTTONUP)
                shell(L"https://sv1.porthex.io/");
            if (LOWORD(lp) == WM_RBUTTONUP) {
                POINT pt;
                GetCursorPos(&pt);
                context(h, *w, MAKELPARAM(pt.x, pt.y));
            }
            return 0;
        }
        if (msg == WM_DISPLAYCHANGE || msg == WM_DPICHANGED ||
            msg == WM_SETTINGCHANGE && wp == SPI_SETWORKAREA) {
            if (!TopBar::placing)
                SetTimer(h, reflow, 350, nullptr);
            return 0;
        }
    }
    switch (msg) {
    case WM_NCHITTEST: {
        POINT pt{x, y};
        ScreenToClient(h, &pt);
        if ((field && !w->hit(pt.x, pt.y)) || (w == &Calendar::widget && !Calendar::expanded && pt.y >= 226))
            return HTTRANSPARENT;
        if (w->position.unlocked && (field || (pt.y < 39 && !w->hit(pt.x, pt.y))))
            return HTCAPTION;
        return HTCLIENT;
    }
    case WM_MOVING:
        if (secondary && w->position.unlocked) {
            constrain(*reinterpret_cast<RECT *>(lp), *w);
            return TRUE;
        }
        break;
    case WM_EXITSIZEMOVE: {
        RECT r;
        if (secondary && w->position.unlocked && GetWindowRect(h, &r)) {
            constrain(r, *w);
            savePosition(*w, {r.left - work.left, r.top - work.top, 1});
            reflowWindows();
        }
        return 0;
    }
    case WM_NCRBUTTONDOWN:
        if (wp == HTCAPTION)
            return 0;
        break;
    case WM_NCRBUTTONUP:
        if (wp == HTCAPTION) {
            context(h, *w, lp);
            return 0;
        }
        break;
    case WM_SETCURSOR:
        if (LOWORD(lp) == HTCAPTION) {
            SetCursor(LoadCursor(nullptr, IDC_SIZEALL));
            return TRUE;
        }
        if (LOWORD(lp) == HTCLIENT) {
            POINT pt;
            bool active = GetCursorPos(&pt) && ScreenToClient(h, &pt) && w->hit(pt.x, pt.y);
            SetCursor(LoadCursor(nullptr, active ? IDC_HAND : IDC_ARROW));
            return TRUE;
        }
        break;
    case WM_CONTEXTMENU:
        context(h, *w, lp);
        return 0;
    case WM_MOUSEWHEEL:
    case WM_MOUSEHWHEEL:
        if (vault) {
            Vault::go(Vault::page + (((GET_WHEEL_DELTA_WPARAM(wp) > 0) == (msg == WM_MOUSEHWHEEL)) ? 1 : -1));
            commit();
        }
        return 0;
    case WM_MOUSEMOVE: {
        if (!vault && !field)
            return 0;
        TRACKMOUSEEVENT tr = {sizeof(tr), TME_LEAVE, h, 0};
        TrackMouseEvent(&tr);
        if (field && pressed != w && Field::zoom.goal != -5) {
            Field::zoom.to(Field::emblem, -5, true, .18f, 3.8f);
            commit();
        }
        if (vault)
            Vault::hover(x, y, pressed == w && (wp & MK_LBUTTON));
        return 0;
    }
    case WM_MOUSELEAVE:
        if (vault && Vault::hot != -1) {
            Vault::highlight(-1);
            commit();
        }
        if (field) {
            Field::zoom.to(Field::emblem, 0, true, .17f, 3.5f);
            commit();
        }
        return 0;
    case WM_LBUTTONDOWN:
        pressed = w;
        pressedAction = w->hit(x, y);
        SetCapture(h);
        if (vault)
            Vault::press(x);
        if (field) {
            Field::zoom.to(Field::emblem, 4, true, .07f);
            commit();
        }
        return 0;
    case WM_CANCELMODE:
    case WM_CAPTURECHANGED:
        if (pressed == w) {
            pressed = nullptr;
            if (vault && Vault::dragged) {
                Vault::go(Vault::page);
                commit();
            }
        }
        break;
    case WM_LBUTTONUP:
        if (pressed != w)
            return 0;
        pressed = nullptr;
        if (GetCapture() == h)
            ReleaseCapture();
        if (field)
            Field::zoom.to(Field::emblem, 0, true, .24f, 4.2f);
        if (!(vault && Vault::swipe(x)) && pressedAction && x >= 0 && x < w->width && y >= 0 &&
            y < w->height && w->hit(x, y) == pressedAction)
            w->click(pressedAction);
        commit();
        return 0;
    case WM_TIMER:
        if (wp == closeCards) {
            KillTimer(h, closeCards);
            if (quiet)
                for (auto &p : layout)
                    if (p.item.collapsible)
                        ShowWindow(p.item.hwnd, SW_HIDE);
            return 0;
        }
        if (wp == reflow) {
            KillTimer(h, reflow);
            reflowWindows();
            return 0;
        }
        if (w->timer) {
            w->timer(wp);
            if (!top)
                commit();
        }
        return 0;
    }
    return DefWindowProc(h, msg, wp, lp);
} catch (...) {
    PostQuitMessage(3);
    return 0;
}

void createWindows(HINSTANCE instance) {
    WNDCLASS wc = {};
    wc.hInstance = instance;
    wc.lpfnWndProc = procedure;
    wc.lpszClassName = className;
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
    if (!RegisterClass(&wc))
        throw runtime_error("Window class");
    TopBar::widget.width = GetSystemMetrics(SM_CXSCREEN);

    for (auto &pos : layout) {
        auto &w = pos.item;
        Widget::Position saved;
        DWORD bytes = sizeof(saved);
        if (!trial && &w != &TopBar::widget &&
            RegGetValue(HKEY_CURRENT_USER, layoutKey, w.name, RRF_RT_REG_BINARY, nullptr, &saved, &bytes) ==
                ERROR_SUCCESS &&
            bytes == sizeof(saved) && saved.unlocked <= 1)
            w.position = saved;
        w.hwnd = CreateWindowEx(WS_EX_NOREDIRECTIONBITMAP | WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW, className,
                                w.name, WS_POPUP, 0, 0, w.width, w.height, nullptr, nullptr, instance, &w);
        if (!w.hwnd)
            throw runtime_error("Window creation");
        ok(comp->CreateTargetForHwnd(w.hwnd, TRUE, &w.target));
        w.root = layer();
        ok(w.target->SetRoot(w.root.Get()));
        ok(comp->CreateEffectGroup(&w.fade));
        ok(w.root->SetEffect(w.fade.Get()));
        w.mount();
    }
    commit();
    ok(comp->WaitForCommitCompletion());
    TopBar::attach();
    reflowWindows();
    if (!trial)
        TopBar::switchTo(-1);
}
int test() {
    set<wstring> ids;
    for (auto &p : layout)
        if (!ids.insert(p.item.name).second || !p.item.mount || !p.item.hit || !p.item.click)
            return 5;
    if (Vault::game.empty() || Vault::cell(320, 125) != -1 || Vault::hit(33, 65) != 1 ||
        Vault::hit(25, 204) || (Vault::hit(310, 204) != 0) != (Vault::game.size() > 11))
        return 6;
    if (!Calendar::hit(100, 90) || Calendar::hit(60, 20) || !Field::hit(120, 90) ||
        Accounts::hit(60, 20) || !Accounts::hit(282, 19) || TopBar::hit(151, 20))
        return 11;
    for (int i = 0; i < 2; ++i) {
        Accounts::available[i] = true;
        if (Accounts::hit(92, 60 + 96 * i) || Accounts::hit(92, 85 + 96 * i) != Accounts::Usage + i)
            return 12;
    }
    Vault::Game unsafe{L"x", Vault::game[0].image, L"cmd.exe", L"/c test"};
    if (Vault::allowed(unsafe))
        return 7;
    Provider a(L"job_test.py", 150), b(L"job_test.py", 150), c(L"job_test.py", 150);
    auto tests = base / L"tests";
    if (!a.start(python, tests) || a.start(python, tests) || !b.start(python, tests) ||
        !c.start(python, tests) || !c.queued || Provider::active != 2)
        return 8;
    Sleep(250);
    if (a.poll(python, tests) != Provider::Error || !c.queued || c.poll(python, tests) != Provider::Running ||
        !c.process)
        return 9;
    b.stop();
    c.stop();
    return Provider::active ? 10 : 0;
}
int WINAPI wWinMain(HINSTANCE hi, HINSTANCE, LPWSTR args, int) {
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    trial = wstring(args) == L"--bench";
    wchar_t path[32768];
    GetModuleFileName(nullptr, path, 32768);
    base = fs::path(path).parent_path();
    assets = base / L"assets";
    if (!GetEnvironmentVariable(L"LOCALAPPDATA", path, 32768))
        return 1;
    stateDir = fs::path(path) / L"Porthex/Corpo";
    python = fs::path(path) / L"hermes/hermes-agent/venv/Scripts/python.exe";
    DWORD length = GetEnvironmentVariable(L"PORTHEX_PYTHON", path, 32768);
    if (length) {
        if (length >= 32768 || !fs::path(path).is_absolute())
            return 1;
        python = path;
    }
    int code = 0;
    HANDLE mutex = nullptr;
    try {
        Vault::library();
        if (wstring(args) == L"--self-test")
            return test();
        mutex = CreateMutex(nullptr, FALSE, L"Local\\Porthex.Corpo");
        if (!mutex || GetLastError() == ERROR_ALREADY_EXISTS)
            return 4;
        fs::create_directories(stateDir);
        ok(CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED));
        initGraphics();
        createWindows(hi);
        MSG msg = {};
        while (GetMessage(&msg, nullptr, 0, 0) > 0) {
            TranslateMessage(&msg);
            DispatchMessage(&msg);
        }
        code = (int)msg.wParam;
    } catch (const exception &e) {
        OutputDebugStringA(e.what());
        code = 2;
    }
    closing = true;
    TopBar::cleanup();
    for (auto &p : layout)
        if (p.item.hwnd)
            DestroyWindow(p.item.hwnd);
    if (mutex)
        CloseHandle(mutex);
    return code;
}
