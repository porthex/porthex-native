#pragma once
#include "Host.h"
namespace Accounts {
void mount();
int hit(int, int);
void click(int);
void timer(UINT_PTR);
void accounts(bool read = false);
void state(bool);
Widget widget{L"AIAccounts", 344, 232, true, mount, hit, click, timer};
Feed feed(L"accounts.py", widget, state);
Visual bar[2], spinner;
Axis bars[2];
bool used[2] = {}, available[2] = {};
float remaining[2] = {};
map<wstring, wstring> ai;
void accounts(bool read) {
    if (read) {
        auto data = values(stateDir / L"accounts.inc");
        if (data.count(L"AIAccountsUpdated"))
            ai = move(data);
        else
            feed.failed = true;
    }
    paint(widget.face, 344, 232, [&](Draw &d) {
        d.head(232, L"AI ACCOUNTS",
               feed.busy     ? L"REFRESHING ..."
               : feed.failed ? L"FAILED / RETRY"
                             : L"HERMES / REFRESH");
        d.rect(16, 135, 312, 1, rule);
        for (int i = 0; i < 2; i++) {
            auto key = [&](wstring s) { return ai[s + to_wstring(i + 1)]; };
            auto plan = key(L"Plan");
            auto raw = key(L"Remaining");
            auto label = key(L"Account");
            float y = 96.f * i;
            available[i] = !raw.empty() && raw.find_first_not_of(L"0123456789") == wstring::npos &&
                           plan != L"LIVE DATA ERROR" && plan != L"NOT CONNECTED";
            remaining[i] = available[i] ? clamp(float(_wtoi(raw.c_str())), 0.f, 100.f) : 0.f;
            int val = available[i] ? int(used[i] ? 100 - remaining[i] : remaining[i]) : 0;
            unsigned color = !available[i]        ? red
                             : plan == L"FREE"    ? 0x76cce6
                             : plan == L"PROLITE" ? 0xffb863
                             : plan == L"PRO"     ? 0xcfa6ff
                                                  : 0x71e1b6;
            d.text(label, 16, y + 45, 165, 32, 13.5f, ink, 0, L"Segoe UI", true);
            d.text(plan, 182, y + 45, 87, 32, 10.5f, color, 0, L"Consolas", true);
            d.text(available[i] ? to_wstring(val) + L"%" : L"--", 264, y + 42, 64, 38, 23, ink, 1,
                   L"Bahnschrift", true);
            d.rect(16, y + 83, 312, 5, rule);
            d.text(available[i] ? (used[i] ? L"SESSION USED" : L"SESSION LEFT") : L"UNAVAILABLE", 16, y + 92,
                   110, 25, 11, gray);
            d.text(key(L"Renewal"), 130, y + 92, 198, 25, 11, gray, 1);
            float x = 312.f * val / 100 - 312;
            if (read) {
                bars[i].jump(x);
                ok(bar[i]->SetOffsetX(x));
            } else if (bars[i].goal != x)
                bars[i].to(bar[i], x, false, .295f, 2.15f);
        }
    });
}
void addBars() {
    for (int i = 0; i < 2; i++) {
        auto region = layer(widget.root, 16, 83.f + 96 * i);
        auto clip = D2D1::RectF(0, 0, 312, 5);
        ok(region->SetClip(clip));
        bar[i] = layer(region);
        paint(bar[i], 312, 5, [&](Draw &d) { d.rect(0, 0, 312, 5, i ? 0xd7d4cf : red); });
        auto lines = layer(region);
        paint(lines, 312, 5, [&](Draw &d) {
            for (int j = 1; j <= 25; j++)
                d.rect(floorf(j * 12.48f) - 2, 0, 2, 5, panel);
        });
    }
    spinner = layer(widget.root, -80, 38);
    paint(spinner, 72, 2, [](Draw &d) { d.rect(0, 0, 72, 2, red); });
    accounts(true);
}

void state(bool success) {
    if (feed.busy) {
        if (motion) {
            Animation a;
            ok(comp->CreateAnimation(&a));
            ok(a->AddCubic(0, 16, 480, 0, 0));
            ok(a->AddCubic(.5, 256, -480, 0, 0));
            ok(a->AddRepeat(1, 1));
            ok(spinner->SetOffsetX(a.Get()));
        } else
            ok(spinner->SetOffsetX(16.f));
    } else
        ok(spinner->SetOffsetX(-80.f));
    accounts(success);
}
void timer(UINT_PTR id) { feed.onTimer(id); }
void mount() {
    widget.face = layer(widget.root);
    addBars();
    if (!trial)
        SetTimer(widget.hwnd, 5, 300000, nullptr);
}
enum { Refresh = 1, Subscription, Usage };
int hit(int x, int y) {
    if (x < 12 || x >= 334)
        return 0;
    if (y < 39)
        return x >= 184 && !feed.busy ? Refresh : 0;
    int i = y >= 136;
    int offset = y - i * 96;
    if (offset >= 77 && offset < 126 && available[i])
        return Usage + i;
    return offset >= 45 && offset < 76 && x < 182 ? Subscription : 0;
}
void click(int action) {
    if (action == Refresh)
        feed.refresh();
    else if (action == Subscription)
        shell(L"https://chatgpt.com/#settings/Subscription");
    else {
        int i = action - Usage;
        used[i] = !used[i];
        accounts();
    }
}
} // namespace Accounts
