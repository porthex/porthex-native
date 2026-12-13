#pragma once
#include "Host.h"
namespace Vault {
void mount();
int hit(int, int);
void click(int);
Widget widget{L"Games", 344, 226, true, mount, hit, click, nullptr};
struct Game {
    wstring title, image, target, args;
    Visual tile, hot;
    ComPtr<IDCompositionEffectGroup> effect;
};
vector<Game> game;
Visual belt;
Axis scroll;
int page = 0, hot = -1, fromX = 0;
float fromOffset = 0;
bool dragged = false;
ULONGLONG dragTime = 0;
int pages() { return (int(game.size()) + 10) / 11; }
wstring number(int n) { return (n < 10 ? L"0" : L"") + to_wstring(n); }
bool allowed(Game &item) {
    auto &target = item.target;
    auto &args = item.args;
    if (!regex_match(item.image, wregex(LR"(icons/[a-zA-Z0-9._ -]+\.png)")) ||
        !fs::is_regular_file(assets / item.image))
        return false;
    if (regex_match(target, wregex(LR"(steam://rungameid/[0-9]+)")))
        return args.empty();
    if (regex_match(target, wregex(LR"(links/[a-zA-Z0-9._ ()-]+\.lnk)")) && args.empty()) {
        if (!fs::is_regular_file(assets / target))
            return false;
        target = (assets / target).make_preferred().wstring();
        return true;
    }
    if (target == LR"(D:\Games\Riot Games\Riot Client\RiotClientServices.exe)")
        return args == L"--launch-product=league_of_legends --launch-patchline=live" ||
               args == L"--launch-product=teamfighttactics --launch-patchline=live";
    if (target == L"explorer.exe" &&
        args == LR"a("shell:AppsFolder\Microsoft.MicrosoftSolitaireCollection_8wekyb3d8bbwe!App")a") {
        wchar_t path[MAX_PATH];
        if (!GetWindowsDirectory(path, MAX_PATH))
            return false;
        target = (fs::path(path) / target).wstring();
        return true;
    }
    return false;
}
void library() {
    auto file = base / L"games.tsv";
    ifstream in(fs::exists(file) ? file : base / L"games.example.tsv");
    string s;
    while (getline(in, s)) {
        Game it;
        for (auto field : {&it.title, &it.image, &it.target}) {
            auto i = s.find('\t');
            if (i == string::npos)
                throw runtime_error("invalid game entry");
            *field = utf8(s.substr(0, i));
            s.erase(0, i + 1);
        }
        it.args = utf8(s);
        if (allowed(it))
            game.push_back(move(it));
    }
    if (game.empty())
        throw runtime_error("No games found");
}
void header() {
    paint(widget.face, 344, 226, [](Draw &d) {
        d.head(226, L"GAME VAULT", to_wstring(game.size()) + L" SHORTCUTS");
        d.rect(16, 184, 312, 1, rule);
        d.text(L"< PREV", 16, 185, 75, 38, 12, gray);
        d.text(L"NEXT >", 250, 185, 78, 38, 12, gray, 1);
        d.text(number(page + 1) + L" / " + number(pages()), 101, 185, 142, 38, 12, red, 2);
    });
}
void vault() {
    header();
    auto mask = layer(widget.root, 10, 44);
    auto clip = D2D1::RectF(0, 0, 324, 139);
    ok(mask->SetClip(clip));
    belt = layer(mask);
    for (int i = 0; i < (int)game.size(); i++) {
        auto &gm = game[i];
        int j = i % 11;
        auto cell = layer(belt, float(i / 11 * 324 + j % 6 * 54), float(j / 6 * 69));
        gm.tile = layer(cell);
        gm.hot = layer(cell);
        ok(comp->CreateEffectGroup(&gm.effect));
        ok(gm.effect->SetOpacity(0.f));
        ok(gm.hot->SetEffect(gm.effect.Get()));
        for (bool hi : {false, true})
            paint(hi ? gm.hot : gm.tile, 54, 69, [&](Draw &d) {
                if (hi)
                    d.rect(0, 0, 54, 69, 0x231e21);
                d.image(assets / gm.image, hi ? 9.f : 11.f, hi ? 6.f : 9.f, hi ? 36.f : 32.f,
                        hi ? 36.f : 32.f, !hi);
                d.text(gm.title, 0, 43, 54, 21, gm.title.size() > 8 ? 8.7f : 9.6f, hi ? red : ink, 2,
                       L"Arial Narrow", true);
            });
    }
}
void highlight(int index) {
    if (hot == index)
        return;
    for (int i : {hot, index})
        if (i >= 0) {
            auto &gm = game[i];
            float to = i == index ? 1.f : 0.f;
            if (motion)
                ok(gm.effect->SetOpacity(curve(1 - to, to, .14f).Get()));
            else
                ok(gm.effect->SetOpacity(to));
        }
    hot = index;
}
void go(int p) {
    highlight(-1);
    page = clamp(p, 0, pages() - 1);
    header();
    scroll.to(belt, -324.f * page, false, .27f, 2.25f);
}

int cell(int x, int y) {
    if (x < 10 || x >= 334 || y < 44 || y >= 182)
        return -1;
    int j = (x - 10) / 54 + (y - 44) / 69 * 6;
    int i = page * 11 + j;
    return j < 11 && i < (int)game.size() ? i : -1;
}
void press(int x) {
    dragged = false;
    fromX = x;
    fromOffset = scroll.value();
    dragTime = GetTickCount64();
}
void hover(int x, int y, bool down) {
    if (down && (dragged || abs(x - fromX) > 6)) {
        highlight(-1);
        dragged = true;
        float px = fromOffset + x - fromX;
        float end = -324.f * (pages() - 1);
        if (px > 0)
            px *= .12f;
        if (px < end)
            px = end + (px - end) * .12f;
        scroll.jump(px);
        ok(belt->SetOffsetX(px));
        commit();
    } else if (!down && cell(x, y) != hot) {
        highlight(cell(x, y));
        commit();
    }
}
bool swipe(int x) {
    int dx = x - fromX;
    if (!dragged && abs(dx) <= 10)
        return false;
    int limit = GetTickCount64() - dragTime < 220 ? 30 : 82;
    go(abs(dx) > limit ? page + (dx < 0 ? 1 : -1) : page);
    return true;
}
enum { Previous = -1, Next = -2 };
int hit(int x, int y) {
    if (y >= 184 && y < 226) {
        if (x < 100 && page > 0)
            return Previous;
        return x > 244 && page + 1 < pages() ? Next : 0;
    }
    return fabs(scroll.value() + page * 324) < 1 ? cell(x, y) + 1 : 0;
}
void click(int action) {
    if (action == Previous || action == Next)
        go(page + (action == Next ? 1 : -1));
    else
        shell(game[action - 1].target, game[action - 1].args);
}
void mount() {
    widget.face = layer(widget.root);
    vault();
}
} // namespace Vault
