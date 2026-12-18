#pragma once
#define NOMINMAX
#include <windows.h>
#include <objidl.h>
#include <gdiplus.h>
#include <cmath>
#include "Session.h"

namespace gem {
    using namespace Gdiplus;
    constexpr DWORD White = 0xfff6faff, Gold = 0xffffda85, Aqua = 0xff67f6e7, Muted = 0xffb6c9ea;
    constexpr float Pi = 3.14159265f;
    inline float clamp(float x) { return x < 0 ? 0 : x>1 ? 1 : x; }
    inline DWORD alpha(DWORD c, float v) { return (c & 0xffffff) | (DWORD(clamp(v) * 255) << 24); }
    inline float ease(float t) { t = clamp(t);return t * t * (3 - 2 * t); }
    struct Painter {
        Graphics& g;
        void box(float x, float y, float w, float h, float r, DWORD c, DWORD bottom = 0, DWORD edge = 0, float penWidth = 1.2f) {
            GraphicsPath p;
            float d = 2 * r;
            p.AddArc(x, y, d, d, 180.f, 90.f);p.AddArc(x + w - d, y, d, d, 270.f, 90.f);
            p.AddArc(x + w - d, y + h - d, d, d, 0.f, 90.f);p.AddArc(x, y + h - d, d, d, 90.f, 90.f);p.CloseFigure();
            if (bottom) {
                LinearGradientBrush b(PointF(x, y - 1), PointF(x, y + h + 1), Color(c), Color(bottom));
                g.FillPath(&b, &p);
            }
            else { SolidBrush b(c);g.FillPath(&b, &p); }
            if (edge) { Pen outline(edge, penWidth);g.DrawPath(&outline, &p); }
        }
        void line(float x, float y, float u, float v, DWORD c, float width = 1.7f) {
            Pen p(c, width);p.SetLineCap(LineCapRound, LineCapRound, DashCapRound);g.DrawLine(&p, x, y, u, v);
        }
        void dot(float x, float y, float r, DWORD c) {
            SolidBrush b(c);g.FillEllipse(&b, x - r, y - r, r * 2, r * 2);
        }
        void star(float x, float y, float r, DWORD c) {
            PointF p[8];for (int i = 0;i < 8;++i) {
                float a = i * Pi / 4, t = (i % 2 ? .245f : 1.f) * r;
                p[i] = { x + std::cos(a) * t,y + std::sin(a) * t };
            }
            SolidBrush b(c);g.FillPolygon(&b, p, 8);
        }
        void label(const wchar_t* str, float x, float y, float w, float h, float px, DWORD c,
            bool bold = false, int align = 0, const wchar_t* face = L"Microsoft YaHei UI") {
            Font font(face, px, bold ? FontStyleBold : FontStyleRegular, UnitPixel);
            StringFormat fmt;
            fmt.SetAlignment(StringAlignment(align));
            fmt.SetLineAlignment(StringAlignmentCenter);fmt.SetFormatFlags(StringFormatFlagsNoWrap);
            SolidBrush ink(c);
            g.DrawString(str, -1, &font, RectF(x, y, w, h), &fmt, &ink);
        }
        void icon(Action a, float x, float y, DWORD c, bool on = true);
    };
    // 背景和五颗切面宝石只加载、绘制一次。每帧复用透明纹理。
    struct Art {
        IStream* stream = nullptr;
        Bitmap* scene = nullptr;
        Bitmap* jewels[6]{};
        Art();
        ~Art();
        Art(const Art&) = delete;
        Art& operator=(const Art&) = delete;
    };
    enum class Layer { All, Base, Hud, Stats, Marks, Motion };
    struct Sprites {
        Bitmap* tile[6]{};
        float zoom = 1, left = 0, top = 0;
        int size = 0;
        ~Sprites() { for (auto ptr : tile) delete ptr; }
        void prepare(const Art& art, float z, float x, float y) {
            zoom = z;left = x;top = y;
            int dim = int(S * z + .5f);
            if (size == dim) return;
            size = dim;
            for (int k = 1;k <= 5;++k) {
                delete tile[k];
                tile[k] = new Bitmap(size, size, PixelFormat32bppPARGB);
                Graphics g(tile[k]);g.Clear(0);
                g.SetInterpolationMode(InterpolationModeHighQualityBilinear);
                g.DrawImage(art.jewels[k], 0, 0, size, size);
            }
        }
    };
    void render(Graphics& g, const Session& ui, const Art& art, Layer layer = Layer::All, const Sprites* sprites = nullptr);
}