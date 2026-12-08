#define NOMINMAX
#include <windows.h>
#include <cmath>
#include <cstdint>
#include <vector>

#pragma comment(lib, "msimg32.lib")

namespace {

    template <typename T>
    constexpr T ClampVal(T v, T lo, T hi) {
        return (v < lo) ? lo : (hi < v) ? hi : v;
    }

    struct RGBColor {
        float r, g, b;
    };

    constexpr RGBColor LerpColor(RGBColor a, RGBColor b, float t) {
        return {
            a.r + (b.r - a.r) * t,
            a.g + (b.g - a.g) * t,
            a.b + (b.b - a.b) * t
        };
    }

    // Stops: 0.0 White -> 0.2 Red -> 0.4 Black -> 0.6 Yellow -> 0.8 Black -> 1.0 White
    RGBColor SampleGradientMap(float u) {
        u = ClampVal(u, 0.0f, 1.0f);

        static constexpr RGBColor kStops[6] = {
            { 255.0f, 255.0f, 255.0f }, // 0.0: White
            { 255.0f,   0.0f,   0.0f }, // 0.2: Red
            { 0.0f,   0.0f,   0.0f }, // 0.4: Black
            { 255.0f, 0.0f,   255.0f }, // 0.6: Yellow
            { 0.0f,   0.0f,   0.0f }, // 0.8: Black
            { 255.0f, 255.0f, 255.0f }  // 1.0: White
        };

        const float scaled = u * 5.0f;
        const int seg = ClampVal(static_cast<int>(scaled), 0, 4);
        const float localT = scaled - static_cast<float>(seg);
        return LerpColor(kStops[seg], kStops[seg + 1], localT);
    }

    // Separable box blur on 32-bit BGRA pixels (stride = w * 4 bytes)
    void BlurBGRA(uint8_t* pixels, int w, int h, int radius) {
        if (radius <= 0 || w <= 0 || h <= 0) return;

        std::vector<uint8_t> temp(static_cast<size_t>(w) * h * 4);
        const int win = radius * 2 + 1;

        // Horizontal pass
        for (int y = 0; y < h; ++y) {
            int sumB = 0, sumG = 0, sumR = 0, sumA = 0;
            const int rowOffset = y * w * 4;

            for (int k = -radius; k <= radius; ++k) {
                int sx = ClampVal(k, 0, w - 1);
                const uint8_t* p = pixels + rowOffset + sx * 4;
                sumB += p[0];
                sumG += p[1];
                sumR += p[2];
                sumA += p[3];
            }

            for (int x = 0; x < w; ++x) {
                uint8_t* out = temp.data() + rowOffset + x * 4;
                out[0] = static_cast<uint8_t>(sumB / win);
                out[1] = static_cast<uint8_t>(sumG / win);
                out[2] = static_cast<uint8_t>(sumR / win);
                out[3] = static_cast<uint8_t>(sumA / win);

                int addX = ClampVal(x + radius + 1, 0, w - 1);
                int remX = ClampVal(x - radius, 0, w - 1);
                const uint8_t* pAdd = pixels + rowOffset + addX * 4;
                const uint8_t* pRem = pixels + rowOffset + remX * 4;

                sumB += pAdd[0] - pRem[0];
                sumG += pAdd[1] - pRem[1];
                sumR += pAdd[2] - pRem[2];
                sumA += pAdd[3] - pRem[3];
            }
        }

        // Vertical pass
        for (int x = 0; x < w; ++x) {
            int sumB = 0, sumG = 0, sumR = 0, sumA = 0;

            for (int k = -radius; k <= radius; ++k) {
                int sy = ClampVal(k, 0, h - 1);
                const uint8_t* p = temp.data() + (sy * w + x) * 4;
                sumB += p[0];
                sumG += p[1];
                sumR += p[2];
                sumA += p[3];
            }

            for (int y = 0; y < h; ++y) {
                uint8_t* out = pixels + (y * w + x) * 4;
                out[0] = static_cast<uint8_t>(sumB / win);
                out[1] = static_cast<uint8_t>(sumG / win);
                out[2] = static_cast<uint8_t>(sumR / win);
                out[3] = static_cast<uint8_t>(sumA / win);

                int addY = ClampVal(y + radius + 1, 0, h - 1);
                int remY = ClampVal(y - radius, 0, h - 1);
                const uint8_t* pAdd = temp.data() + (addY * w + x) * 4;
                const uint8_t* pRem = temp.data() + (remY * w + x) * 4;

                sumB += pAdd[0] - pRem[0];
                sumG += pAdd[1] - pRem[1];
                sumR += pAdd[2] - pRem[2];
                sumA += pAdd[3] - pRem[3];
            }
        }
    }

    LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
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

} // namespace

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
    (void)fRadius;
    (void)fRadius1;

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

        auto* pixels = static_cast<uint8_t*>(ppvBits);
        const float t = static_cast<float>(nTicks) * 0.05f;

        for (int y = 0; y < h; ++y) {
            for (int x = 0; x < w; ++x) {
                const int index = (y * w + x) * 4;

                // Example normalized gradient coordinate [0..1] driven by luminance + wave
                const float lum = (0.299f * pixels[index + 2] +
                    0.587f * pixels[index + 1] +
                    0.114f * pixels[index + 0]) / 255.0f;
                const float wave = 0.5f + 0.5f * std::sin((static_cast<float>(x) * 0.01f) +
                    (static_cast<float>(y) * 0.01f) + t);
                const float u = ClampVal(0.65f * lum + 0.35f * wave, 0.0f, 1.0f);

                const RGBColor mapped = SampleGradientMap(u);
                pixels[index + 0] = static_cast<uint8_t>(ClampVal(mapped.b, 0.0f, 255.0f)); // B
                pixels[index + 1] = static_cast<uint8_t>(ClampVal(mapped.g, 0.0f, 255.0f)); // G
                pixels[index + 2] = static_cast<uint8_t>(ClampVal(mapped.r, 0.0f, 255.0f)); // R
                pixels[index + 3] = 255;                                                     // A
            }
        }

        // Apply blur after gradient mapping (run twice for a softer result)
        BlurBGRA(pixels, w, h, 4);
        BlurBGRA(pixels, w, h, 4);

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
        // Sleep(16);
    }

    DestroyWindow(hwnd);
    UnregisterClass(wc.lpszClassName, hInstance);
    return 0;
}