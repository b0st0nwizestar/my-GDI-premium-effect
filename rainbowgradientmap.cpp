#include <windows.h>
#include <cmath>
#include <cstdint>
#include <algorithm>
#pragma comment(lib, "msimg32.lib")

namespace {

    struct ColorF {
        float r, g, b;
    };

    inline float clamp01(float v) {
        return max(0.0f, min(1.0f, v));
    }

    inline ColorF lerpColor(const ColorF& a, const ColorF& b, float t) {
        t = clamp01(t);
        return {
            a.r + (b.r - a.r) * t,
            a.g + (b.g - a.g) * t,
            a.b + (b.b - a.b) * t
        };
    }

    // 4-point rainbow gradient map for t in [0, 1]
    ColorF gradientMap4Rainbow(float t) {
        static const ColorF stops[10] = {
                { 0.50f, 0.00f, 0.50f }, // 1. Deep Violet
                { 0.29f, 0.00f, 0.51f }, // 2. Indigo
                { 0.00f, 0.25f, 1.00f }, // 3. Royal Blue
                { 0.00f, 0.75f, 1.00f }, // 4. Sky Blue
                { 0.00f, 1.00f, 0.80f }, // 5. Turquoise / Cyan
                { 0.10f, 1.00f, 0.25f }, // 6. Bright Green
                { 0.70f, 1.00f, 0.05f }, // 7. Lime / Chartreuse
                { 1.00f, 0.85f, 0.00f }, // 8. Yellow
                { 1.00f, 0.45f, 0.00f }, // 9. Orange
                { 1.00f, 0.05f, 0.15f }  // 10. Vivid Red
        };

        t = t - std::floor(t); // wrap smoothly into [0, 1)
        float scaled = t * 9.0f;
        int idx = min(8, static_cast<int>(scaled));
        float frac = scaled - static_cast<float>(idx);
        return lerpColor(stops[idx], stops[idx + 1], frac);
    }

    inline uint8_t toByte(float v) {
        return static_cast<uint8_t>(clamp01(v) * 255.0f + 0.5f);
    }

} // namespace

int main() {
    HDC screenDc = GetDC(NULL);
    HDC hdcCopy = CreateCompatibleDC(screenDc);
    int w = GetSystemMetrics(SM_CXSCREEN);
    int h = GetSystemMetrics(SM_CYSCREEN);

    BITMAPINFO bmpi = { 0 };
    bmpi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bmpi.bmiHeader.biWidth = w;
    bmpi.bmiHeader.biHeight = -h; // top-down DIB so y = 0 is top of screen
    bmpi.bmiHeader.biPlanes = 1;
    bmpi.bmiHeader.biBitCount = 32;
    bmpi.bmiHeader.biCompression = BI_RGB;

    RGBQUAD* rgbquad = nullptr;
    HBITMAP bmp = CreateDIBSection(screenDc, &bmpi, DIB_RGB_COLORS, (void**)&rgbquad, NULL, 0);
    HGDIOBJ oldBmp = SelectObject(hdcCopy, bmp);

    ReleaseDC(NULL, screenDc);

    int i = 0;

    while (true) {
        HDC hdc = GetDC(NULL);
        StretchBlt(hdcCopy, 0, 0, w, h, hdc, 0, 0, w, h, SRCCOPY);

        float phase = static_cast<float>(i) * 0.02f;

        if (rgbquad != nullptr) {
            for (int y = 0; y < h; ++y) {
                for (int x = 0; x < w; ++x) {
                    RGBQUAD& px = rgbquad[y * w + x];

                    float sr = px.rgbRed / 255.0f;
                    float sg = px.rgbGreen / 255.0f;
                    float sb = px.rgbBlue / 255.0f;

                    float lum = 0.299f * sr + 0.587f * sg + 0.114f * sb;
                    ColorF mapped = gradientMap4Rainbow(lum + phase);

                    px.rgbRed = toByte(mapped.r);
                    px.rgbGreen = toByte(mapped.g);
                    px.rgbBlue = toByte(mapped.b);
                }
            }
        }

        StretchBlt(hdc, 0, 0, w, h, hdcCopy, 0, 0, w, h, SRCCOPY);
        ReleaseDC(NULL, hdc);

        ++i;
        Sleep(10);
    }

    SelectObject(hdcCopy, oldBmp);
    DeleteObject(bmp);
    DeleteDC(hdcCopy);
    return 0;
}