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

    uint32_t NextRand(uint32_t& state) {
        state ^= state << 13;
        state ^= state >> 17;
        state ^= state << 5;
        return state;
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

    // Rainbow gradient map: Red -> Yellow -> Green -> Cyan -> Blue -> Magenta -> Red
    RGBColor SampleRainbowMap(float u) {
        u = u - std::floor(u); // Wrap [0..1)

        static constexpr RGBColor kRainbow[7] = {
            { 255.0f,   0.0f,   0.0f }, // 0.00: Red
            { 255.0f, 255.0f,   0.0f }, // 0.17: Yellow
            { 0.0f, 255.0f,   0.0f }, // 0.33: Green
            { 0.0f, 255.0f, 255.0f }, // 0.50: Cyan
            { 0.0f,   0.0f, 255.0f }, // 0.67: Blue
            { 255.0f,   0.0f, 255.0f }, // 0.83: Magenta
            { 255.0f,   0.0f,   0.0f }  // 1.00: Red
        };

        const float scaled = u * 6.0f;
        const int seg = ClampVal(static_cast<int>(scaled), 0, 5);
        const float localT = scaled - static_cast<float>(seg);
        return LerpColor(kRainbow[seg], kRainbow[seg + 1], localT);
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
    (void)cx;
    (void)cy;
    (void)fRadius1;

    uint32_t rng = 0x9E3779B9u;
    std::vector<uint8_t> srcCopy(static_cast<size_t>(w) * h * 4);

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

        auto* dstPixels = static_cast<uint8_t*>(ppvBits);
        std::memcpy(srcCopy.data(), dstPixels, srcCopy.size());

        const float t = static_cast<float>(nTicks);
        const int shakeX = static_cast<int>(std::sin(t * 1.9f) * 8.0f) +
            static_cast<int>(NextRand(rng) % 7) - 3;
        const int shakeY = static_cast<int>(std::cos(t * 2.3f) * 4.0f) +
            static_cast<int>(NextRand(rng) % 5) - 2;

        // Glitch burst intensity + scanline tear offset
        const float burst = 0.5f + 0.5f * std::sin(t * 0.37f);
        const int rgbShift = static_cast<int>(4.0f + burst * 24.0f);

        for (int y = 0; y < h; ++y) {
            const int bandSeed = static_cast<int>(NextRand(rng) & 0xFFu);
            const int tearX = (bandSeed > 235)
                ? (static_cast<int>(NextRand(rng) % 61) - 30)
                : 0;

            for (int x = 0; x < w; ++x) {
                const int index = (y * w + x) * 4;

                // Shaken + torn source coordinates for RGB split
                const int baseX = ClampVal(x + shakeX + tearX, 0, w - 1);
                const int baseY = ClampVal(y + shakeY, 0, h - 1);

                const int rx = ClampVal(baseX + rgbShift, 0, w - 1);
                const int gx = ClampVal(baseX, 0, w - 1);
                const int bx = ClampVal(baseX - rgbShift, 0, w - 1);

                const int idxR = (baseY * w + rx) * 4;
                const int idxG = (baseY * w + gx) * 4;
                const int idxB = (baseY * w + bx) * 4;

                const uint8_t glitchedR = srcCopy[idxR + 2];
                const uint8_t glitchedG = srcCopy[idxG + 1];
                const uint8_t glitchedB = srcCopy[idxB + 0];

                // Compute rainbow coordinate from glitched luminance + animated phase
                const float lum = (0.299f * glitchedR +
                    0.587f * glitchedG +
                    0.114f * glitchedB) / 255.0f;
                const float phase = lum * 1.35f + (static_cast<float>(x) / max(1, w)) * 0.4f + t * 0.02f;
                const RGBColor rainbow = SampleRainbowMap(phase);

                // Blend glitched RGB with rainbow gradient map
                const float mixFactor = 0.65f;
                const float finalR = glitchedR * (1.0f - mixFactor) + rainbow.r * mixFactor;
                const float finalG = glitchedG * (1.0f - mixFactor) + rainbow.g * mixFactor;
                const float finalB = glitchedB * (1.0f - mixFactor) + rainbow.b * mixFactor;

                dstPixels[index + 0] = static_cast<uint8_t>(ClampVal(finalB, 0.0f, 255.0f)); // B
                dstPixels[index + 1] = static_cast<uint8_t>(ClampVal(finalG, 0.0f, 255.0f)); // G
                dstPixels[index + 2] = static_cast<uint8_t>(ClampVal(finalR, 0.0f, 255.0f)); // R
                dstPixels[index + 3] = 255;                                                   // A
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
        // Sleep(16);
    }

    DestroyWindow(hwnd);
    UnregisterClass(wc.lpszClassName, hInstance);
    return 0;
}