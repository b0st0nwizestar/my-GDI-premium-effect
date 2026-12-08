#include <windows.h>
#include <cmath>
#include <cstdint>
#include <algorithm>
#pragma comment(lib, "msimg32.lib")
struct Vec3 {
	float x, y, z;
};

struct Point2D {
	int x, y;
};

// Projects a rotating 3D cube bounded by [left, top, right, bottom] onto 2D screen space
// and draws its edges and shaded faces using the given HDC.
void CubePoints(HDC hdc, int left, int top, int right, int bottom, float angleX, float angleY) {
	const float cx = (left + right) * 0.5f;
	const float cy = (top + bottom) * 0.5f;
	const float size = (right - left) * 0.5f;
	const float fov = size * 2.5f;

	// 8 vertices of a unit cube centered at origin
	static const Vec3 verts[8] = {
		{ -1.f, -1.f, -1.f },{ 1.f, -1.f, -1.f },
		{ 1.f,  1.f, -1.f },{ -1.f,  1.f, -1.f },
		{ -1.f, -1.f,  1.f },{ 1.f, -1.f,  1.f },
		{ 1.f,  1.f,  1.f },{ -1.f,  1.f,  1.f }
	};

	// 6 quad faces (indices into verts)
	static const int faces[6][4] = {
		{ 0, 1, 2, 3 }, // front
		{ 5, 4, 7, 6 }, // back
		{ 4, 0, 3, 7 }, // left
		{ 1, 5, 6, 2 }, // right
		{ 3, 2, 6, 7 }, // top
		{ 4, 5, 1, 0 }  // bottom
	};

	const float cosX = std::cos(angleX), sinX = std::sin(angleX);
	const float cosY = std::cos(angleY), sinY = std::sin(angleY);

	Point2D projected[8];
	for (int i = 0; i < 8; ++i) {
		// Rotate around X
		float y1 = verts[i].y * cosX - verts[i].z * sinX;
		float z1 = verts[i].y * sinX + verts[i].z * cosX;
		float x1 = verts[i].x;

		// Rotate around Y
		float x2 = x1 * cosY + z1 * sinY;
		float z2 = -x1 * sinY + z1 * cosY;
		float y2 = y1;

		// Perspective projection
		float depth = z2 + 3.0f;
		float scale = (depth > 0.1f) ? (fov / depth) : 1.0f;

		projected[i].x = static_cast<int>(cx + x2 * size * 0.5f * scale);
		projected[i].y = static_cast<int>(cy + y2 * size * 0.5f * scale);
	}

	// Draw faces with GDI Polygon
	for (int f = 0; f < 6; ++f) {
		POINT pts[4];
		for (int k = 0; k < 4; ++k) {
			pts[k].x = projected[faces[f][k]].x;
			pts[k].y = projected[faces[f][k]].y;
		}
		Polygon(hdc, pts, 4);
	}
}
int main() {
	const int screenW = GetSystemMetrics(SM_CXSCREEN);
	const int screenH = GetSystemMetrics(SM_CYSCREEN);
	const int cubeSize = 20;
	int x = 10;
	int y = 10;
	int vx = 10;
	int vy = 10;
	float angleX = 0.0f;
	float angleY = 0.0f;
	COLORREF currentColor = RGB(255, 255, 255);
	int frame = 0;
	while (true) {
		HDC hdc = GetDC(nullptr);
		if (!hdc) {
			break;
		}
		x += vx;
		y += vy;
		if (x <= 0) {
			x = 0;
			vx = -vx;
		}
		else if (x + cubeSize >= screenW) {
			x = screenW - cubeSize;
			vx = -vx;
		}

		if (y <= 0) {
			y = 0;
			vy = -vy;
		}
		else if (y + cubeSize >= screenH) {
			y = screenH - cubeSize;
			vy = -vy;
		}
		/*if (++frame % 15 == 0) {
			currentColor = RGB(std::rand() % 256, std::rand() % 256, std::rand() % 256);
		}*/
		HPEN pen = CreatePen(PS_SOLID, 5, RGB(rand() % 256, rand() % 256, rand() % 256));
		HBRUSH brush = CreateSolidBrush(currentColor);
		HGDIOBJ oldPen = SelectObject(hdc, pen);
		HGDIOBJ oldBrush = SelectObject(hdc, brush);
		CubePoints(hdc, x, y, x + cubeSize, y + cubeSize, angleX, angleY);
		angleX += 0.05f;
		angleY += 0.07f;
		SelectObject(hdc, oldPen);
		SelectObject(hdc, oldBrush);
		DeleteObject(pen);
		DeleteObject(brush);
		ReleaseDC(nullptr, hdc);
		Sleep(7);
	}
	return 0;
}