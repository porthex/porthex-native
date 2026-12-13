#pragma once
#include "Draw.h"
#include "Providers.h"
#include <array>
#include <set>
#include <regex>
fs::path base, assets, stateDir, python;
bool quiet = false, trial = false;
void commit() { ok(comp->Commit()); }
wstring utf8(string a) {
    if (!a.empty() && a.back() == '\r')
        a.pop_back();
    int n = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, a.data(), (int)a.size(), nullptr, 0);
    if (!a.empty() && !n)
        throw runtime_error("invalid UTF8");
    wstring s(n, 0);
    if (n)
        MultiByteToWideChar(CP_UTF8, 0, a.data(), (int)a.size(), s.data(), n);
    return s;
}
map<wstring, wstring> values(fs::path p) {
    ifstream in(p);
    map<wstring, wstring> m;
    string s;
    if (!in || fs::file_size(p) > 65536)
        return {};
    while (getline(in, s)) {
        size_t eq = s.find('=');
        if (eq != string::npos)
            m[utf8(s.substr(0, eq))] = utf8(s.substr(eq + 1));
    }
    return m;
}

struct Widget {
    const wchar_t *name;
    int width, height;
    bool collapsible;
    void (*mount)();
    int (*hit)(int, int); // Zero is passive; the same action drives hover, press and release.
    void (*click)(int);
    void (*timer)(UINT_PTR);
    struct Position {
        LONG x = -1, y = -1;
        DWORD unlocked = 0;
    } position;
    HWND hwnd = nullptr;
    ComPtr<IDCompositionTarget> target;
    Visual root, face;
    ComPtr<IDCompositionEffectGroup> fade;
};
void focusMode();
void shell(const wstring &target, const wstring &args = L"") {
    if (!trial && (INT_PTR)ShellExecute(nullptr, L"open", target.c_str(),
                                        args.empty() ? nullptr : args.c_str(), nullptr, SW_SHOWNORMAL) <= 32)
        MessageBeep(MB_ICONWARNING);
}
// Providers share one concurrency budget and never receive a UI or shell handle.
struct Feed {
    Provider job;
    Widget &owner;
    void (*render)(bool);
    bool busy = false, failed = false;
    Feed(const wchar_t *entry, Widget &window, void (*draw)(bool))
        : job(entry), owner(window), render(draw) {}
    void refresh() {
        if (busy)
            return;
        busy = job.start(python, base / L"providers");
        failed = !busy;
        if (busy)
            SetTimer(owner.hwnd, 4, 150, nullptr);
        render(false);
    }
    void onTimer(UINT_PTR id) {
        if (id == 5) {
            if (!quiet && IsWindowVisible(owner.hwnd))
                refresh();
            return;
        }
        if (id != 4 || !busy)
            return;
        auto r = job.poll(python, base / L"providers");
        if (r == Provider::Running)
            return;
        KillTimer(owner.hwnd, 4);
        busy = false;
        failed = r == Provider::Error;
        render(!failed);
    }
};
