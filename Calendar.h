#pragma once
#include "Host.h"
namespace Calendar {
void mount();
int hit(int x, int y) { return x >= 12 && x < 332 && y >= 39 && y < 150; }
void toggleDate(int);
void timer(UINT_PTR);
void calendar();
Widget widget{L"Calendar", 344, 447, true, mount, hit, toggleDate, timer};
Visual drawer;
Axis slide;
bool expanded = false;
int dayKey = 0;
Feed feed(L"calendar_feed.py", widget, [](bool) { calendar(); });
void calendar() {
    auto cal = values(stateDir / L"calendar.inc");
    time_t tt = time(nullptr);
    tm day;
    localtime_s(&day, &tt);
    tm end = day;
    end.tm_mon++;
    end.tm_mday = 0;
    end.tm_hour = 12;
    mktime(&end);
    int first = (day.tm_wday - day.tm_mday + 35) % 7;
    wchar_t wk[32], dd[4], name[40], mo[40];
    wcsftime(wk, 32, L"LOCAL / W%W", &day);
    wcsftime(dd, 4, L"%d", &day);
    wcsftime(name, 40, L"%A", &day);
    wcsftime(mo, 40, L"%B %Y", &day);
    CharUpperBuffW(mo, (DWORD)wcslen(mo));
    paint(drawer, 344, 222, [&](Draw &d) {
        d.box(222);
        for (int i = 0; i < 7; i++)
            d.text(wstring(1, L"MTWTFSS"[i]), 18.f + 44 * i, 4, 44, 28, 12, gray, 2);
        for (int i = 0; i < end.tm_mday; i++) {
            int j = i + first;
            float x = 18.f + 44 * (j % 7), y = 34.f + 30 * (j / 7);
            bool active = i + 1 == day.tm_mday;
            if (active)
                d.rect(x + 6, y + 1, 32, 26, red);
            d.text(to_wstring(i + 1), x, y, 44, 28, 15, active ? panel : ink, 2);
        }
    });
    paint(widget.face, 344, 226, [&](Draw &d) {
        d.head(226, L"CALENDAR", feed.busy ? L"REFRESHING ..." : feed.failed ? L"RETRY" : wk);
        d.text(dd, 12, 40, 104, 110, 82, red, 0, L"Bahnschrift", true);
        d.text(name, 118, 62, 143, 39, 23, ink, 0, L"Bahnschrift", true);
        d.text(mo, 119, 98, 149, 25, 12, gray);
        for (int i = 0; i < end.tm_mday; i++) {
            int j = i + first;
            d.rect(259.f + 10 * (j % 7), 70.f + 9 * (j / 7), 7, 6, i + 1 == day.tm_mday ? red : 0x454449);
        }
        d.rect(16, 149, 312, 1, rule);
        d.text(cal[L"CalendarStatus"], 16, 157, 312, 28, 13, ink, 0, L"Segoe UI", true);
        d.text(cal[L"CalendarDetail"], 16, 184, 312, 26, 12, gray, 0, L"Segoe UI");
    });
}
void toggleDate(int) {
    expanded = !expanded;
    auto h = widget.hwnd;
    KillTimer(h, 2);
    if (expanded)
        SetWindowRgn(h, nullptr, FALSE);
    else
        SetTimer(h, 2, 310, nullptr);
    slide.to(drawer, expanded ? 225.f : 0.f, true, .274f, 2.1f);
}

void timer(UINT_PTR id) {
    if (id == 1) {
        SYSTEMTIME t;
        GetLocalTime(&t);
        int key = t.wYear * 10000 + t.wMonth * 100 + t.wDay;
        if (dayKey != key) {
            dayKey = key;
            calendar();
        }
    }
    if (id == 2) {
        KillTimer(widget.hwnd, 2);
        if (!expanded)
            SetWindowRgn(widget.hwnd, CreateRectRgn(0, 0, 344, 226), FALSE);
    }
    feed.onTimer(id);
}
void mount() {
    drawer = layer(widget.root);
    widget.face = layer(widget.root);
    SetWindowRgn(widget.hwnd, CreateRectRgn(0, 0, 344, 226), FALSE);
    timer(1);
    SetTimer(widget.hwnd, 1, 60000, nullptr);
    if (!trial && fs::exists(stateDir / L"google_widget_token.json"))
        SetTimer(widget.hwnd, 5, 300000, nullptr);
}
} // namespace Calendar
