// Kenarları yumuşatılmış basit şekiller. FLTK'nin çizimi her sistemde (özellikle Windows GDI)
// kenar yumuşatmadığı için pikseller burada hesaplanır; XP dahil her yerde aynı görünür.
#ifndef DRAW_H
#define DRAW_H
#include <FL/Fl.H>
#include <FL/fl_draw.H>
#include <math.h>
#include <algorithm>
#include <vector>

namespace draw {
struct Bitmap {
    int x, y, w, h;
    std::vector<unsigned char> px;
    Bitmap(int x_, int y_, int w_, int h_, Fl_Color bg) : x(x_), y(y_), w(w_), h(h_), px((size_t)w_ * h_ * 3) {
        unsigned char c[3];
        Fl::get_color(bg, c[0], c[1], c[2]);
        for (size_t i = 0; i < px.size(); i++) px[i] = c[i % 3];
    }
    // cover: piksel merkezinin şekle uzaklığı (negatif = içeride)
    void blend(int i, int j, const unsigned char c[3], float dist) {
        const float a = std::min(1.0f, std::max(0.0f, 0.5f - dist));
        if (a <= 0) return;
        unsigned char* p = &px[((size_t)j * w + i) * 3];
        for (int k = 0; k < 3; k++) p[k] = (unsigned char)(p[k] + (c[k] - p[k]) * a + 0.5f);
    }
    // Koordinatlar bitmap'e göredir.
    void roundRect(float rx, float ry, float rw, float rh, float r, Fl_Color color, float stroke = 0) {
        unsigned char c[3];
        Fl::get_color(color, c[0], c[1], c[2]);
        r = std::min(r, std::min(rw, rh) / 2);
        const float cx = rx + rw / 2, cy = ry + rh / 2;
        for (int j = 0; j < h; j++)
            for (int i = 0; i < w; i++) {
                const float qx = fabsf(i + 0.5f - cx) - (rw / 2 - r), qy = fabsf(j + 0.5f - cy) - (rh / 2 - r);
                const float ox = std::max(qx, 0.0f), oy = std::max(qy, 0.0f);
                float d = sqrtf(ox * ox + oy * oy) + std::min(std::max(qx, qy), 0.0f) - r;
                if (stroke > 0) d = fabsf(d + stroke / 2) - stroke / 2;
                blend(i, j, c, d);
            }
    }
    // Tepeden başlayıp saat yönünde `part` (0..1) kadar dolu, uçları yuvarlak halka.
    void ring(float radius, float width, float part, Fl_Color track, Fl_Color color) {
        unsigned char t[3], c[3];
        Fl::get_color(track, t[0], t[1], t[2]);
        Fl::get_color(color, c[0], c[1], c[2]);
        const float pi = 3.14159265f, cx = w / 2.0f, cy = h / 2.0f, half = width / 2;
        const float end = part * 2 * pi, ex = radius * sinf(end), ey = -radius * cosf(end);
        for (int j = 0; j < h; j++)
            for (int i = 0; i < w; i++) {
                const float dx = i + 0.5f - cx, dy = j + 0.5f - cy;
                const float band = fabsf(sqrtf(dx * dx + dy * dy) - radius) - half;
                if (band > 0.5f) continue;
                blend(i, j, t, band);
                if (part <= 0) continue;
                float a = atan2f(dx, -dy);
                if (a < 0) a += 2 * pi;
                if (part >= 1 || a <= end) { blend(i, j, c, band); continue; }
                const float d0 = sqrtf(dx * dx + (dy + radius) * (dy + radius));
                const float d1 = sqrtf((dx - ex) * (dx - ex) + (dy - ey) * (dy - ey));
                blend(i, j, c, std::min(d0, d1) - half);
            }
    }
    void show() const { fl_draw_image(&px[0], x, y, w, h, 3); }
};
}
#endif
