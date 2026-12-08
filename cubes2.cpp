#include <windows.h>
#include <cmath>
#include <cstdint>
#include <vector>

#pragma comment(lib, "msimg32.lib")

int main() {
    HDC hdcScreen = GetDC(NULL);
    HDC hdcCopy = CreateCompatibleDC(hdcScreen);

    int w = GetSystemMetrics(SM_CXSCREEN);
    int h = GetSystemMetrics(SM_CYSCREEN);

    BITMAPINFO bmpi = { 0 };
    bmpi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bmpi.bmiHeader.biWidth = w;
    bmpi.bmiHeader.biHeight = -h; // Top-down DIB for predictable pixel indexing
    bmpi.bmiHeader.biPlanes = 1;
    bmpi.bmiHeader.biBitCount = 32;
    bmpi.bmiHeader.biCompression = BI_RGB;

    RGBQUAD* rgbquad = nullptr;
    HBITMAP bmp = CreateDIBSection(hdcScreen, &bmpi, DIB_RGB_COLORS, (void**)&rgbquad, NULL, 0);
    HGDIOBJ oldBmp = SelectObject(hdcCopy, bmp);

    ReleaseDC(NULL, hdcScreen);

    const int blockSize = 70;   // 6x6 mosaic tiles
    const int sampleSize = 74; // Source region sampled per tile
    int i = 0;

    // Press ESC to exit the loop cleanly
    while (!(GetAsyncKeyState(VK_ESCAPE) & 0x8000)) {
        hdcScreen = GetDC(NULL);

        // Capture current screen into hdcCopy
        BitBlt(hdcCopy, 0, 0, w, h, hdcScreen, 0, 0, SRCCOPY);

        // Pixelate screen into blockSize x blockSize tiles
        for (int y = 0; y < h; y += blockSize) {
            for (int x = 0; x < w; x += blockSize) {
                int srcW = (x + sampleSize <= w) ? sampleSize : (w - x);
                int srcH = (y + sampleSize <= h) ? sampleSize : (h - y);

                StretchBlt(
                    hdcCopy, x, y, blockSize, blockSize,
                    hdcCopy, x, y, srcW, srcH,
                    SRCCOPY
                );
            }
        }

        // Draw processed frame back to screen
        BitBlt(hdcScreen, 0, 0, w, h, hdcCopy, 0, 0, SRCCOPY);

        ReleaseDC(NULL, hdcScreen);
        i++;
        Sleep(10);
    }

    SelectObject(hdcCopy, oldBmp);
    DeleteObject(bmp);
    DeleteDC(hdcCopy);

    return 0;
}