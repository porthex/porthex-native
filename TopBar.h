#pragma once
#include "Host.h"
#include <iphlpapi.h>
#include <mmdeviceapi.h>
#include <endpointvolume.h>
#include <atomic>
#include <mutex>
namespace TopBar {
void mount();
int hit(int, int);
void switchTo(int);
void timer(UINT_PTR);
Widget widget{L"TopBar", 0, 36, false, mount, hit, [](int id) { switchTo(id - 1); }, timer};
constexpr UINT barMessage = WM_APP + 10, trayMessage = WM_APP + 11, sampled = WM_APP + 12;
UINT explorerReady = RegisterWindowMessage(L"TaskbarCreated");
APPBARDATA bar = {sizeof(bar)};
bool registered = false, placing = false, full = false;
NOTIFYICONDATA icon = {sizeof(icon)};
Visual metrics, profile;
wstring lastMetrics;
int lastProfile = -1;
Provider workspace(L"workspace.py", 5000);
void switchTo(int n) {
    if (workspace.process || workspace.queued || trial)
        return;
    workspace.selection = n;
    if (workspace.start(python, base / L"providers"))
        SetTimer(widget.hwnd, 10, 120, nullptr);
}
int current() {
    const wchar_t *key = LR"(Software\Microsoft\Windows\CurrentVersion\Explorer\VirtualDesktops)";
    GUID id = {}, ids[64];
    DWORD bytes = sizeof(id);
    if (RegGetValue(HKEY_CURRENT_USER, key, L"CurrentVirtualDesktop", RRF_RT_REG_BINARY, nullptr, &id,
                    &bytes) != ERROR_SUCCESS ||
        bytes != sizeof(id))
        return -1;
    bytes = sizeof(ids);
    if (RegGetValue(HKEY_CURRENT_USER, key, L"VirtualDesktopIDs", RRF_RT_REG_BINARY, nullptr, ids, &bytes) !=
        ERROR_SUCCESS)
        return -1;
    for (unsigned i = 0; i < bytes / sizeof(GUID); i++)
        if (IsEqualGUID(id, ids[i]))
            return i;
    return -1;
}
void place() {
    if (placing || !registered)
        return;
    placing = true;
    bar.uEdge = ABE_TOP;
    bar.rc = {0, 0, GetSystemMetrics(SM_CXSCREEN), 36};
    SHAppBarMessage(ABM_QUERYPOS, &bar);
    bar.rc.bottom = bar.rc.top + 36;
    SHAppBarMessage(ABM_SETPOS, &bar);
    SetWindowPos(bar.hWnd, full ? HWND_BOTTOM : HWND_TOPMOST, bar.rc.left, bar.rc.top,
                 bar.rc.right - bar.rc.left, 36, SWP_NOACTIVATE | (full ? SWP_HIDEWINDOW : SWP_SHOWWINDOW));
    placing = false;
}
void attach() {
    if (trial)
        return;
    bar.hWnd = widget.hwnd;
    bar.uCallbackMessage = barMessage;
    registered = SHAppBarMessage(ABM_NEW, &bar) != 0;
    place();
    icon.hWnd = widget.hwnd;
    icon.uID = 1;
    icon.uFlags = NIF_ICON | NIF_MESSAGE;
    icon.uCallbackMessage = trayMessage;
    if (!icon.hIcon)
        icon.hIcon = (HICON)LoadImage(nullptr, (assets / L"PorthexOffline.ico").c_str(), IMAGE_ICON, 0, 0,
                                      LR_LOADFROMFILE);
    if (icon.hIcon)
        Shell_NotifyIcon(NIM_ADD, &icon);
}
// Network/audio reads are single-flight. Never wait for a driver on the compositor's thread.
struct Reading {
    ULONGLONG at = 0, in = 0, out = 0;
    int volume = -1, battery = -1;
};
Reading next, last;
std::mutex guard;
PTP_WORK task = nullptr;
atomic<bool> pending = false;
void CALLBACK sample(PTP_CALLBACK_INSTANCE, void *, PTP_WORK) {
    Reading r;
    r.at = GetTickCount64();
    MIB_IF_TABLE2 *table = nullptr;
    if (GetIfTable2(&table) == NO_ERROR) {
        for (ULONG i = 0; i < table->NumEntries; i++) {
            auto &row = table->Table[i];
            if (row.OperStatus == IfOperStatusUp && row.InterfaceAndOperStatusFlags.HardwareInterface) {
                r.in += row.InOctets;
                r.out += row.OutOctets;
            }
        }
        FreeMibTable(table);
    }
    SYSTEM_POWER_STATUS power = {};
    if (GetSystemPowerStatus(&power) && power.BatteryLifePercent <= 100 && !(power.BatteryFlag & 128))
        r.battery = power.BatteryLifePercent;
    HRESULT init = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    if (SUCCEEDED(init)) {
        {
            ComPtr<IMMDeviceEnumerator> e;
            ComPtr<IMMDevice> dev;
            ComPtr<IAudioEndpointVolume> v;
            float level;
            BOOL muted = FALSE;
            if (SUCCEEDED(CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_INPROC_SERVER,
                                           IID_PPV_ARGS(&e))) &&
                SUCCEEDED(e->GetDefaultAudioEndpoint(eRender, eMultimedia, &dev)) &&
                SUCCEEDED(dev->Activate(__uuidof(IAudioEndpointVolume), CLSCTX_ALL, nullptr,
                                        (void **)v.GetAddressOf())) &&
                SUCCEEDED(v->GetMasterVolumeLevelScalar(&level))) {
                v->GetMute(&muted);
                r.volume = muted ? 0 : int(level * 100 + .5f);
            }
        }
        CoUninitialize();
    }
    {
        lock_guard<mutex> lock(guard);
        next = r;
    }
    pending = false;
    PostMessage(widget.hwnd, sampled, 0, 0);
}
void drawProfile() {
    int n = current();
    if (n == lastProfile && lastProfile != -1)
        return;
    lastProfile = n;
    paint(profile, 210, 36, [&](Draw &d) {
        d.text(n == 0   ? L"QUIET"
               : n == 1 ? L"WORK"
               : n == 2 ? L"DEEP FOCUS"
                        : L"PORTHEX",
               0, 0, 210, 36, 12, gray, 2);
    });
    paint(widget.face, widget.width, 36, [&](Draw &d) {
        d.rect(0, 0, float(widget.width), 36, 0x101212);
        d.rect(0, 35, float(widget.width), 1, 0x242627);
        for (int i = 0; i < 3; i++) {
            float x = 18.f + 29 * i;
            if (n == i)
                d.rect(x, 6, 24, 24, 0x282b2c);
            d.text(L"0" + to_wstring(i + 1), x, 0, 24, 36, 12, n == i ? ink : gray, 2);
        }
        d.text(L"PROFILE", 116, 0, 72, 36, 12, gray);
    });
}
void present() {
    Reading r;
    {
        lock_guard<mutex> lock(guard);
        r = next;
    }
    SYSTEMTIME t;
    GetLocalTime(&t);
    auto rate = [&](ULONGLONG a, ULONGLONG b) {
        if (!last.at || r.at <= last.at || a < b)
            return wstring(L"--");
        double v = (a - b) * 1000. / (r.at - last.at);
        int i = 0;
        while (v >= 1024 && i < 3) {
            v /= 1024;
            i++;
        }
        wchar_t s[24];
        swprintf_s(s, L"%.0f%lsB/s", v,
                   static_cast<const wchar_t *>(i == 0   ? L""
                                                : i == 1 ? L"K"
                                                : i == 2 ? L"M"
                                                         : L"G"));
        return wstring(s);
    };
    wchar_t clock[8];
    swprintf_s(clock, L"%02d:%02d", t.wHour, t.wMinute);
    auto text = rate(r.in, last.in) + L" DOWN   " + rate(r.out, last.out) + L" UP   VOL " +
                (r.volume < 0 ? L"--" : to_wstring(r.volume)) +
                (r.battery < 0 ? L"" : L"   " + to_wstring(r.battery) + L"%") + L"   " + clock;
    last = r;
    drawProfile();
    if (text != lastMetrics) {
        paint(metrics, 450, 36, [&](Draw &d) { d.text(text, 0, 0, 450, 36, 12, ink, 1); });
        lastMetrics = text;
    }
    commit();
}
void timer(UINT_PTR id) {
    if (id == 10 && workspace.poll(python, base / L"providers") != Provider::Running) {
        KillTimer(widget.hwnd, 10);
        drawProfile();
        commit();
    }
    if (id == 9 && task && !full && !pending.exchange(true))
        SubmitThreadpoolWork(task);
}
int hit(int x, int y) {
    if (x < 18 || x >= 105 || (x - 18) % 29 >= 24 || y < 6 || y >= 30 || trial || workspace.process ||
        workspace.queued)
        return 0;
    int n = (x - 18) / 29;
    return n == lastProfile ? 0 : n + 1;
}
void mount() {
    widget.face = layer(widget.root);
    profile = layer(widget.root, float(widget.width / 2 - 105), 0);
    metrics = layer(widget.root, float(widget.width - 470), 0);
    drawProfile();
    task = CreateThreadpoolWork(sample, nullptr, nullptr);
    SetTimer(widget.hwnd, 9, 1000, nullptr);
    timer(9);
}
void cleanup() {
    if (registered) {
        registered = false;
        SHAppBarMessage(ABM_REMOVE, &bar);
    }
    if (icon.hIcon) {
        Shell_NotifyIcon(NIM_DELETE, &icon);
        DestroyIcon(icon.hIcon);
    }
    if (task) {
        WaitForThreadpoolWorkCallbacks(task, TRUE);
        CloseThreadpoolWork(task);
        task = nullptr;
    }
}
} // namespace TopBar
