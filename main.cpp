#include <cstdlib>
#include <cstdint>
#include <fstream>
#include <array>
#include <cmath>
#include <iostream>
#include <vector>
#include <string>
#include <algorithm>
#include <SDL3/SDL.h>
#include <future>
#include <thread>
#include <chrono>

struct Point {
    float x, y;
};

struct Line {
    Point a, b;
};

struct Triangle {
    Point a, b, c;
};

Point pointToScreen(Point point, int width, int height) {
    point.x = std::clamp(point.x * width/2 + width/2, 0.0f, float(width - 1));
    point.y = std::clamp(-point.y * height/2 + height/2, 0.0f, float(height - 1));
    return point;
}

Line lineToScreen(Line line, int width, int height) {
    line.a = pointToScreen(line.a, width, height);
    line.b = pointToScreen(line.b, width, height);
    return line;
}

Triangle triangleToScreen(Triangle triangle, int width, int height) {
    triangle.a = pointToScreen(triangle.a, width, height);
    triangle.b = pointToScreen(triangle.b, width, height);
    triangle.c = pointToScreen(triangle.c, width, height);
    return triangle;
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

void drawTriangle(std::vector<uint32_t>& array, Triangle triangle, int width, int height) {
    int max_x = std::max({triangle.a.x, triangle.b.x, triangle.c.x});
    int min_x = std::min({triangle.a.x, triangle.b.x, triangle.c.x});
    int max_y = std::max({triangle.a.y, triangle.b.y, triangle.c.y});
    int min_y = std::min({triangle.a.y, triangle.b.y, triangle.c.y});

    max_x = std::clamp(float(max_x), 0.0f, float(width - 1));
    min_x = std::clamp(float(min_x), 0.0f, float(width - 1));
    max_y = std::clamp(float(max_y), 0.0f, float(height - 1));
    min_y = std::clamp(float(min_y), 0.0f, float(height - 1));

    for (int y = min_y; y <= max_y; ++y) {
        for (int x = min_x; x <= max_x; ++x) {
            if (insideTriangle(triangle, {float(x + 0.5f), float(y + 0.5f)})) {
                uint8_t r = x % max_x;
                uint8_t g = y % max_y;
                uint8_t b = 128;
                uint8_t a = 255;
                array[y * width + x] = (r << 24) | (g << 16) | (b << 8) | a;
            };
        };
    };
}

void FXAA(std::vector<uint32_t>& array, int width, int height) {
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            uint32_t p = array[y * width + x];
            uint8_t r = (p >> 24) & 0xFF;
            uint8_t g = (p >> 16) & 0xFF;
            uint8_t b = (p >> 8)  & 0xFF;
            uint8_t a = p & 0xFF;
            int left = y * width + std::clamp(x - 1, 0, width - 1);
            int right = y * width + std::clamp(x + 1, 0, width - 1);
            array[left] = (r << 24) | (g << 16) | (b << 8) | a;
            array[right] = (r << 24) | (g << 16) | (b << 8) | a;
        };
    };
}

int main() {
    const int width = 768, height = 512;

    std::vector<uint32_t> buffer(width * height);

    // 2. Initialize SDL, Window, Renderer, and Streaming Texture
    SDL_Init(SDL_INIT_VIDEO);
    SDL_Window* window = SDL_CreateWindow("SDL2 1D Matrix", width, height, 0);
    SDL_Renderer* renderer = SDL_CreateRenderer(window, nullptr);
    SDL_SetRenderVSync(renderer, 1);
    SDL_Texture* texture = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_RGBA8888, SDL_TEXTUREACCESS_STREAMING, width, height);

    Triangle triangleA = triangleToScreen({
        {0.3f, 2.0f},
        {0.5f, -0.49f},
        {-0.5f, -0.5f}
    }, width, height);

    Triangle triangleB = triangleToScreen({
        {0.9f, 0.3f},
        {0.7f, -0.85f},
        {-0.1f, -0.45f}
    }, width, height);

    bool running = true;
    SDL_Event event;
    while (running) {
        while (SDL_PollEvent(&event)) {
            if (event.type == SDL_EVENT_QUIT) running = false;
        }

        std::fill(buffer.begin(), buffer.end(), 0);

        drawTriangle(buffer, triangleA, width, height);
        drawTriangle(buffer, triangleB, width, height);

        triangleA = {
            {triangleA.a.x + 1, triangleA.a.y},
            {triangleA.b.x + 1, triangleA.b.y},
            {triangleA.c.x + 1, triangleA.c.y}
        };

        triangleB = {
            {triangleB.a.x + 1, triangleB.a.y + 2},
            {triangleB.b.x + 1, triangleB.b.y + 2},
            {triangleB.c.x + 1, triangleB.c.y + 2}
        };

        FXAA(buffer, width, height);

        SDL_UpdateTexture(texture, nullptr, buffer.data(), width * sizeof(uint32_t));

        SDL_RenderClear(renderer);
        SDL_RenderTexture(renderer, texture, nullptr, nullptr);
        SDL_RenderPresent(renderer);
    }

    // 5. Cleanup
    SDL_DestroyTexture(texture);
    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);
    SDL_Quit();

    return 0;
}