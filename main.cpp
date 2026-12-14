#include <cstdlib>
#include <cstdint>
#include <fstream>
#include <array>
#include <cmath>
#include <iostream>
#include <vector>
#include <string>
#include <algorithm>

struct Point {
    float x, y;
};

struct Line {
    Point a, b;
};

struct Triangle {
    Point a, b, c;
};

Point pointToScreen(Point point, int W, int H) {
    point.x = std::clamp(point.x * W/2 + W/2, 0.0f, float(W - 1));
    point.y = std::clamp(-point.y * H/2 + H/2, 0.0f, float(H - 1));
    return point;
}

Line lineToScreen(Line line, int W, int H) {
    line.a = pointToScreen(line.a, W, H);
    line.b = pointToScreen(line.b, W, H);
    return line;
}

Triangle triangleToScreen(Triangle triangle, int W, int H) {
    triangle.a = pointToScreen(triangle.a, W, H);
    triangle.b = pointToScreen(triangle.b, W, H);
    triangle.c = pointToScreen(triangle.c, W, H);
    return triangle;
}

void drawLine(std::vector<uint8_t>& array, Line line, int W, int H) {
    int ax = line.a.x;
    int ay = line.a.y;
    
    int bx = line.b.x;
    int by = line.b.y;

    int dx = abs(ax - bx);
    int dy = abs(ay - by);

    if (dx > dy) {
        if (ax > bx) {
            std::swap(ax, bx);
            std::swap(ay, by);
        };
        
        float grad = float(by - ay) / float(bx - ax);
        float y = ay;
        for (int x = ax; x <= bx; ++x) {
            array[round(y) * W + x] = 128;
            y += grad;
        };
    } else {
        if (ay > by) {
            std::swap(ax, bx);
            std::swap(ay, by);
        };

        float grad =  float(bx - ax) / float(by - ay);
        float x = ax;
        for (int y = ay; y <= by; ++y) {
            array[y * W + round(x)] = 128;
            x += grad;
        };
    }
}

bool pointOnRightSideOfLine(Point a, Point b, Point p) {
    Point ap = {p.x - a.x, p.y - a.y};
    Point ab = {b.x - a.x, b.y - a.y};
    Point abperp = {ab.y, -ab.x};

    float dot = ap.x * abperp.x + ap.y * abperp.y;

    if (dot >= 0) {
        return true;
    } else {
        return false;
    }
}

bool insideTriangle(Triangle triangle, Point p) {
    bool right_of_a = pointOnRightSideOfLine(triangle.a, triangle.b, p);
    bool right_of_b = pointOnRightSideOfLine(triangle.b, triangle.c, p);
    bool right_of_c = pointOnRightSideOfLine(triangle.c, triangle.a, p);
    return (right_of_a == right_of_b) && (right_of_b == right_of_c);
}

void drawTriangle(std::vector<uint8_t>& array, Triangle triangle, int W, int H) {
    int max_x = std::max({triangle.a.x, triangle.b.x, triangle.c.x});
    int min_x = std::min({triangle.a.x, triangle.b.x, triangle.c.x});
    int max_y = std::max({triangle.a.y, triangle.b.y, triangle.c.y});
    int min_y = std::min({triangle.a.y, triangle.b.y, triangle.c.y});

    for (int y = min_y; y <= max_y; ++y) {
        for (int x = min_x; x <= max_x; ++x) {
            if (insideTriangle(triangle, {float(x + 0.5f), float(y + 0.5f)})) {
                array[y * W + x] = 128;
            };
        };
    };
}

void renderFrame(std::vector<uint8_t>& array, int W, int H) {
    std::ofstream img("out.ppm", std::ios::binary);
    img << "P6\n" << W << ' ' << H << "\n255\n";   // header

    for (int y = 0; y < H; ++y)
        for (int x = 0; x < W; ++x)
            img << char(array[y*W + x]) << char(0) << char(0); // R, G, B

    img.close();
}

int main() {
    const int W = 256, H = 256;

    std::vector<uint8_t> px(W * H, 0);  // set matrix to black

    Triangle triangleA = triangleToScreen({
        {0.3f, 2.0f},
        {0.5f, -0.49f},
        {-0.5f, -0.5f}
    }, W, H);
    drawTriangle(px, triangleA, W, H);

    Triangle triangleB = triangleToScreen({
        {0.9f, 0.3f},
        {0.7f, -0.85f},
        {-0.1f, -0.45f}
    }, W, H);
    drawTriangle(px, triangleB, W, H);

    renderFrame(px, W, H);
    
    return 0;
}