#include <windows.h>
#include <cmath>
#include <cstdint>
#include <algorithm>
#pragma comment(lib, "msimg32.lib")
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
        StretchBlt(hdcCopy, 0, 0, w / 5, h / 5, hdc, 0, 0, w, h, SRCCOPY);


        StretchBlt(hdc, 0, 0, w, h, hdcCopy, 0, 0, w / 5, h / 5, SRCCOPY);
        ReleaseDC(NULL, hdc);

        ++i;
        Sleep(10);
    }

    SelectObject(hdcCopy, oldBmp);
    DeleteObject(bmp);
    DeleteDC(hdcCopy);
    return 0;
}