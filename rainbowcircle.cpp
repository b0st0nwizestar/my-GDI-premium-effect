#define NOMINMAX
#include <windows.h>
#include <cmath>
#include <cstdint>
#include <algorithm>

#pragma comment(lib, "msimg32.lib")

template <typename T>
constexpr const T& clamp(const T& v, const T& lo, const T& hi) {
    return (v < lo) ? lo : (hi < v) ? hi : v;
}

static uint32_t Xorshift32() {
    static uint32_t state = 0x9E3779B9u;
    state ^= state << 13;
    state ^= state >> 17;
    state ^= state << 5;
    return state;
}

struct RGB8 {
    uint8_t r;
    uint8_t g;
    uint8_t b;
};

struct HSLF {
    float h; // [0, 1)
    float s; // [0, 1]
    float l; // [0, 1]
};

static inline float _sineWave(float t, float freq, float amp) {
    return std::sin(t * freq) * amp;
}

static inline float _cosineWave(float t, float freq, float amp) {
    return std::cos(t * freq) * amp;
}

static HSLF RgbToHsl(uint8_t r8, uint8_t g8, uint8_t b8) {
    const float r = static_cast<float>(r8) / 255.0f;
    const float g = static_cast<float>(g8) / 255.0f;
    const float b = static_cast<float>(b8) / 255.0f;

    const float cMax = std::max({ r, g, b });
    const float cMin = std::min({ r, g, b });
    const float delta = cMax - cMin;

    float h = 0.0f;
    const float l = 0.5f * (cMax + cMin);
    float s = 0.0f;

    if (delta > 0.0f) {
        const float denom = 1.0f - std::fabs(2.0f * l - 1.0f);
        s = (denom > 1e-6f) ? clamp(delta / denom, 0.0f, 1.0f) : 0.0f;

        if (cMax == r) {
            h = (g - b) / delta + (g < b ? 6.0f : 0.0f);
        }
        else if (cMax == g) {
            h = (b - r) / delta + 2.0f;
        }
        else {
            h = (r - g) / delta + 4.0f;
        }
        h /= 6.0f;
    }

    return HSLF{ h, s, l };
}

static float HueToRgb(float p, float q, float t) {
    if (t < 0.0f) t += 1.0f;
    if (t > 1.0f) t -= 1.0f;
    if (t < 1.0f / 6.0f) return p + (q - p) * 6.0f * t;
    if (t < 0.5f) return q;
    if (t < 2.0f / 3.0f) return p + (q - p) * (2.0f / 3.0f - t) * 6.0f;
    return p;
}

static RGB8 HslToRgb(float hueDeg, float saturation, float lightness) {
    float h = std::fmod(hueDeg, 360.0f);
    if (h < 0.0f) h += 360.0f;
    h /= 360.0f;

    const float s = clamp(saturation, 0.0f, 1.0f);
    const float l = clamp(lightness, 0.0f, 1.0f);

    const float q = (l < 0.5f) ? (l * (1.0f + s)) : (l + s - l * s);
    const float p = 2.0f * l - q;

    const float r = HueToRgb(p, q, h + 1.0f / 3.0f);
    const float g = HueToRgb(p, q, h);
    const float b = HueToRgb(p, q, h - 1.0f / 3.0f);

    return RGB8{
        static_cast<uint8_t>(clamp(r * 255.0f, 0.0f, 255.0f)),
        static_cast<uint8_t>(clamp(g * 255.0f, 0.0f, 255.0f)),
        static_cast<uint8_t>(clamp(b * 255.0f, 0.0f, 255.0f))
    };
}

static void SineWave(HDC hdc, int w, int h, float phase, float freq, float amp, int step, BOOL horiz) {
    if (std::fabs(amp) < 0.5f || w <= 0 || h <= 0) return;
    step = std::max(1, step);

    HDC tmpDc = CreateCompatibleDC(hdc);
    HBITMAP tmpBmp = CreateCompatibleBitmap(hdc, w, h);
    HGDIOBJ oldBmp = SelectObject(tmpDc, tmpBmp);
    BitBlt(tmpDc, 0, 0, w, h, hdc, 0, 0, SRCCOPY);

    if (horiz) {
        for (int y = 0; y < h; y += step) {
            const int bandH = std::min(step, h - y);
            const int offset = static_cast<int>(std::sin(static_cast<float>(y) * freq + phase) * amp);
            BitBlt(hdc, offset, y, w, bandH, tmpDc, 0, y, SRCCOPY);
        }
    }
    else {
        for (int x = 0; x < w; x += step) {
            const int bandW = std::min(step, w - x);
            const int offset = static_cast<int>(std::sin(static_cast<float>(x) * freq + phase) * amp);
            BitBlt(hdc, x, offset, bandW, h, tmpDc, x, 0, SRCCOPY);
        }
    }

    SelectObject(tmpDc, oldBmp);
    DeleteObject(tmpBmp);
    DeleteDC(tmpDc);
}

static LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
    case WM_KEYDOWN:
        if (wParam == VK_ESCAPE) {
            DestroyWindow(hwnd);
            return 0;
        }
        break;
    case WM_DESTROY:
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProc(hwnd, msg, wParam, lParam);
}

int main() {
    HINSTANCE hInstance = GetModuleHandle(nullptr);

    const int vx = GetSystemMetrics(SM_XVIRTUALSCREEN);
    const int vy = GetSystemMetrics(SM_YVIRTUALSCREEN);
    const int w = GetSystemMetrics(SM_CXVIRTUALSCREEN);
    const int h = GetSystemMetrics(SM_CYVIRTUALSCREEN);
    if (w <= 0 || h <= 0) return 1;

    WNDCLASS wc = {};
    wc.lpfnWndProc = WndProc;
    wc.hInstance = hInstance;
    wc.lpszClassName = TEXT("LayeredGdiEffectClass");
    RegisterClass(&wc);

    HWND hwnd = CreateWindowEx(
        WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_TOPMOST | WS_EX_TOOLWINDOW,
        wc.lpszClassName,
        TEXT("Layered GDI Effect"),
        WS_POPUP | WS_VISIBLE,
        vx, vy, w, h,
        nullptr, nullptr, hInstance, nullptr
    );
    if (!hwnd) return 1;

    BITMAPINFO bmpInfo = {};
    bmpInfo.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bmpInfo.bmiHeader.biWidth = w;
    bmpInfo.bmiHeader.biHeight = -h; // Top-down DIB
    bmpInfo.bmiHeader.biPlanes = 1;
    bmpInfo.bmiHeader.biBitCount = 32;
    bmpInfo.bmiHeader.biCompression = BI_RGB;

    int nTicks = 0;
    const float fRadius = static_cast<float>(h) / 1.5f;
    const float cx = static_cast<float>(w) / 2.0f;
    const float cy = static_cast<float>(h) / 2.0f;
    const float fRadius1 = std::sqrt(cx * cx + cy * cy);

    MSG msg = {};
    bool running = true;

    while (running) {
        while (PeekMessage(&msg, nullptr, 0, 0, PM_REMOVE)) {
            if (msg.message == WM_QUIT) {
                running = false;
                break;
            }
            TranslateMessage(&msg);
            DispatchMessage(&msg);
        }
        if (!running) break;

        VOID* ppvBits = nullptr;
        HDC hdcScreen = GetDC(nullptr);
        HDC mhdc = CreateCompatibleDC(hdcScreen);
        HBITMAP hbit = CreateDIBSection(mhdc, &bmpInfo, DIB_RGB_COLORS, &ppvBits, nullptr, 0);
        HGDIOBJ oldObj = SelectObject(mhdc, hbit);

        BitBlt(mhdc, 0, 0, w, h, hdcScreen, vx, vy, SRCCOPY);
        GdiFlush();

        uint32_t* pixels = static_cast<uint32_t*>(ppvBits);
        const float t = static_cast<float>(nTicks);
        const float pulse = 0.5f + 0.5f * _sineWave(t, 0.06f, 1.0f); // [0, 1]

        if (pixels) {
            for (int y = 0; y < h; y++) {
                const float dy = static_cast<float>(y) - cy;
                const int rowOffset = y * w;

                for (int x = 0; x < w; x++) {
                    const int index = rowOffset + x;
                    const uint32_t src = pixels[index];

                    // 32-bit BI_RGB layout in memory: 0x00RRGGBB
                    const uint8_t srcR = static_cast<uint8_t>((src >> 16) & 0xFFu);
                    const uint8_t srcG = static_cast<uint8_t>((src >> 8) & 0xFFu);
                    const uint8_t srcB = static_cast<uint8_t>(src & 0xFFu);

                    // Map underlying brightness + radial position + pulsing time onto rainbow hue
                    const HSLF hsl = RgbToHsl(srcR, srcG, srcB);
                    const float dx = static_cast<float>(x) - cx;
                    const float distNorm = clamp(std::sqrt(dx * dx + dy * dy) / std::max(1.0f, fRadius1), 0.0f, 1.0f);
                    const float ringWave = _sineWave(distNorm * 8.0f - t * 0.08f, 1.0f, 35.0f);

                    // Gradient map position: blends luminance, radial falloff, and pulse
                    const float gradPos = clamp(hsl.l * 0.65f + (1.0f - distNorm) * 0.25f + pulse * 0.15f, 0.0f, 1.0f);
                    const float hueDeg = gradPos * 360.0f + t * 4.0f + ringWave;

                    // Keep underlying luminance shape so screen detail remains legible while pulsing
                    const float mappedL = clamp(hsl.l * (0.75f + 0.35f * pulse), 0.08f, 0.92f);
                    const float mappedS = clamp(0.65f + 0.35f * pulse, 0.0f, 1.0f);

                    const RGB8 outRgb = HslToRgb(hueDeg, mappedS, mappedL);
                    pixels[index] = (static_cast<uint32_t>(outRgb.r) << 16) |
                        (static_cast<uint32_t>(outRgb.g) << 8) |
                        static_cast<uint32_t>(outRgb.b);
                }
            }
        }

        POINT ptSrc = { 0, 0 };
        POINT ptDst = { vx, vy };
        SIZE sizeWnd = { w, h };
        BLENDFUNCTION blend = {};
        blend.BlendOp = AC_SRC_OVER;
        blend.SourceConstantAlpha = 255;
        blend.AlphaFormat = 0;
        UpdateLayeredWindow(hwnd, hdcScreen, &ptDst, &sizeWnd, mhdc, &ptSrc, 0, &blend, ULW_ALPHA);
        SetWindowPos(hwnd, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);

        SelectObject(mhdc, oldObj);
        DeleteObject(hbit);
        DeleteDC(mhdc);
        ReleaseDC(nullptr, hdcScreen);

        nTicks++;
        //Sleep(16);
    }

    DestroyWindow(hwnd);
    UnregisterClass(wc.lpszClassName, hInstance);
    return 0;
}