#pragma once
#include <windows.h>
#include <windowsx.h>
#include <shellapi.h>
#include <dcomp.h>
#include <d3d11.h>
#include <d2d1_1.h>
#include <dwrite.h>
#include <wincodec.h>
#include <wrl/client.h>
#include <filesystem>
#include <fstream>
#include <map>
#include <string>
#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <ctime>
#include <vector>
using namespace std;
using Microsoft::WRL::ComPtr;
namespace fs = std::filesystem;
using Visual = ComPtr<IDCompositionVisual2>;
using Surface = ComPtr<IDCompositionSurface>;
using Animation = ComPtr<IDCompositionAnimation>;
void ok(HRESULT h) {
    if (FAILED(h))
        throw runtime_error("Graphics HRESULT " + to_string(h));
}
ComPtr<IDCompositionDesktopDevice> comp;
ComPtr<IDWriteFactory> fonts;
ComPtr<IWICImagingFactory> wic;
bool motion = true;
void initGraphics() {
    ComPtr<ID3D11Device> gpu;
    ComPtr<IDXGIDevice> dx;
    ComPtr<ID2D1Device> d2;
    ok(D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, D3D11_CREATE_DEVICE_BGRA_SUPPORT,
                         nullptr, 0, D3D11_SDK_VERSION, &gpu, nullptr, nullptr));
    ok(gpu.As(&dx));
    ok(D2D1CreateDevice(dx.Get(), nullptr, &d2));
    ok(DCompositionCreateDevice2(d2.Get(), IID_PPV_ARGS(&comp)));
    ok(DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory),
                           (IUnknown **)fonts.GetAddressOf()));
    ok(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&wic)));
    BOOL anim = TRUE;
    SystemParametersInfo(SPI_GETCLIENTAREAANIMATION, 0, &anim, 0);
    motion = anim != FALSE;
}
Visual layer(Visual parent = {}, float x = 0, float y = 0) {
    Visual v;
    ok(comp->CreateVisual(&v));
    ok(v->SetOffsetX(x));
    ok(v->SetOffsetY(y));
    if (parent)
        ok(parent->AddVisual(v.Get(), FALSE, nullptr));
    return v;
}
// Finite Hermite curve on the compositor. No UI timer or repaint in the steady state.
Animation curve(float a, float b, float duration, float gain = 2.35f) {
    Animation f;
    ok(comp->CreateAnimation(&f));
    float d = b - a, t = duration;
    ok(f->AddCubic(0, a, d * gain / t, d * (3 - 2 * gain) / (t * t), d * (gain - 2) / (t * t * t)));
    ok(f->End(t, b));
    return f;
}
struct Axis {
    float start = 0, goal = 0, seconds = .26f, gain = 2.35f;
    ULONGLONG stamp = 0;
    float value() const {
        if (!stamp)
            return goal;
        float x = min(1.f, (GetTickCount64() - stamp) / 1000.f / seconds);
        return start + (goal - start) * x * (gain + x * (3 - 2 * gain + x * (gain - 2)));
    }
    void jump(float x) {
        goal = x;
        stamp = 0;
    }
    void to(Visual v, float x, bool vertical = false, float t = .26f, float g = 2.35f) {
        start = value();
        goal = x;
        stamp = GetTickCount64();
        seconds = t;
        gain = g;
        if (!motion || fabsf(start - x) < .05f) {
            jump(x);
            ok(vertical ? v->SetOffsetY(x) : v->SetOffsetX(x));
            return;
        }
        auto anim = curve(start, x, t, g);
        ok(vertical ? v->SetOffsetY(anim.Get()) : v->SetOffsetX(anim.Get()));
    }
};
constexpr unsigned red = 0xff513e, ink = 0xf2eee8, gray = 0xa3a4aa, panel = 0x131417, rule = 0x38393e;
struct Draw {
    ID2D1DeviceContext *ctx;
    ComPtr<ID2D1SolidColorBrush> brush;
    Draw(ID2D1DeviceContext *c) : ctx(c) { ok(c->CreateSolidColorBrush(D2D1::ColorF(ink), &brush)); }
    void rect(float x, float y, float w, float h, unsigned color) {
        brush->SetColor(D2D1::ColorF(color));
        ctx->FillRectangle(D2D1::RectF(x, y, x + w, y + h), brush.Get());
    }
    void text(const wstring &s, float x, float y, float w, float h, float px, unsigned color = ink,
              int align = 0, const wchar_t *face = L"Consolas", bool bold = false) {
        ComPtr<IDWriteTextFormat> f;
        ok(fonts->CreateTextFormat(face, nullptr,
                                   bold ? DWRITE_FONT_WEIGHT_SEMI_BOLD : DWRITE_FONT_WEIGHT_NORMAL,
                                   DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL, px, L"en-us", &f));
        f->SetTextAlignment((DWRITE_TEXT_ALIGNMENT)align);
        f->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
        f->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
        brush->SetColor(D2D1::ColorF(color));
        ctx->DrawText(s.c_str(), (UINT32)s.size(), f.Get(), D2D1::RectF(x, y, x + w, y + h), brush.Get(),
                      D2D1_DRAW_TEXT_OPTIONS_CLIP);
    }
    void image(const fs::path &file, float x, float y, float width, float height, bool mono = false) {
        ComPtr<IWICBitmapDecoder> decoder;
        ComPtr<IWICBitmapFrameDecode> frame;
        ComPtr<IWICFormatConverter> convert;
        ok(wic->CreateDecoderFromFilename(file.c_str(), nullptr, GENERIC_READ, WICDecodeMetadataCacheOnLoad,
                                          &decoder));
        ok(decoder->GetFrame(0, &frame));
        ok(wic->CreateFormatConverter(&convert));
        ok(convert->Initialize(frame.Get(), GUID_WICPixelFormat32bppPBGRA, WICBitmapDitherTypeNone, nullptr,
                               0, WICBitmapPaletteTypeCustom));
        UINT w, h;
        ok(convert->GetSize(&w, &h));
        if (!w || !h || w > 4096 || h > 4096)
            throw runtime_error("Bad image size");
        vector<BYTE> pixels(w * h * 4);
        ok(convert->CopyPixels(nullptr, w * 4, (UINT)pixels.size(), pixels.data()));
        if (mono)
            for (size_t k = 0; k < pixels.size(); k += 4) {
                auto p = pixels.data() + k;
                auto m = BYTE((p[0] * 29 + p[1] * 150 + p[2] * 77) >> 8);
                p[0] = p[1] = p[2] = m;
            }
        auto prop = D2D1::BitmapProperties1(
            D2D1_BITMAP_OPTIONS_NONE,
            D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED));
        ComPtr<ID2D1Bitmap1> bitmap;
        ok(ctx->CreateBitmap(D2D1::SizeU(w, h), pixels.data(), w * 4, &prop, &bitmap));
        float scale = min(width / w, height / h);
        x += (width - scale * w) / 2;
        y += (height - scale * h) / 2;
        auto dst = D2D1::RectF(x, y, x + w * scale, y + h * scale);
        ctx->DrawBitmap(bitmap.Get(), &dst, 1.f, D2D1_INTERPOLATION_MODE_HIGH_QUALITY_CUBIC, nullptr,
                        nullptr);
    }
    void box(int h) {
        rect(0, 0, 344, (float)h, rule);
        rect(1, 1, 342, float(h - 2), panel);
        for (int i = 0; i < 14; i++) {
            rect(343.f - i, h - 15.f + i, 1, 1, red);
            ctx->SetPrimitiveBlend(D2D1_PRIMITIVE_BLEND_COPY);
            brush->SetColor(D2D1::ColorF(0u, 0.f));
            ctx->FillRectangle(D2D1::RectF(343.f - i, h - 14.f + i, 344, (float)h), brush.Get());
            ctx->SetPrimitiveBlend(D2D1_PRIMITIVE_BLEND_SOURCE_OVER);
        }
    }
    void head(int h, const wstring &label, const wstring &right) {
        box(h);
        text(L"///", 16, 0, 28, 40, 13, red);
        text(label, 44, 0, 145, 40, 13, ink, 0, L"Consolas", true);
        text(right, 184, 0, 144, 40, 11, gray, 1);
        rect(16, 39, 312, 1, rule);
    }
};
template <typename F> void paint(Visual v, int w, int h, F work) {
    Surface s;
    ok(comp->CreateSurface(w, h, DXGI_FORMAT_B8G8R8A8_UNORM, DXGI_ALPHA_MODE_PREMULTIPLIED, &s));
    ComPtr<ID2D1DeviceContext> c;
    POINT offset = {};
    ok(s->BeginDraw(nullptr, IID_PPV_ARGS(&c), &offset));
    c->SetTransform(D2D1::Matrix3x2F::Translation((float)offset.x, (float)offset.y));
    c->Clear(D2D1::ColorF(0u, 0.f));
    c->SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_GRAYSCALE);
    Draw d(c.Get());
    work(d);
    ok(s->EndDraw());
    ok(v->SetContent(s.Get()));
}
