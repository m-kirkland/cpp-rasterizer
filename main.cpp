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
#include <sstream>
#include <glm/glm.hpp>

struct Point {
    float x, y;
};

struct Line {
    Point a, b;
};

struct Triangle {
    Point a, b, c;
};

struct Point3D {
    float x, y, z;
};

struct Triangle3D {
    Point3D a, b, c;
};

struct rgba {
    int r, g, b, a;
};

// Highly inefficient and incomplete obj parser
std::vector<Point3D> LoadObjFile(const std::string& objString) {
    std::vector<Point3D> allPoints;
    std::vector<Point3D> trianglePoints; // each set of 3 points is a triangle

    std::istringstream stream(objString);
    std::string line;

    while (std::getline(stream, line)) {
        if (line.rfind("v ", 0) == 0) { // vertex positions
            std::istringstream lineStream(line.substr(2));
            float x, y, z;
            if (lineStream >> x >> y >> z) {
                allPoints.push_back({x, y, z});
            }
        } 
        else if (line.rfind("f ", 0) == 0) { // face indices
            std::istringstream lineStream(line.substr(2));
            std::string group;
            int i = 0;

            while (lineStream >> group) {
                // Parse the first integer before any '/'
                int pointIndex = std::stoi(group) - 1; // subtract one since indices start at 1 in obj

                if (i >= 3) {
                    size_t n = trianglePoints.size();
                    trianglePoints.push_back(trianglePoints[n - (3 * i - 6)]); // n-gon triangle fan
                    trianglePoints.push_back(trianglePoints[trianglePoints.size() - 2]); // n-gon triangle fan
                }
                trianglePoints.push_back(allPoints[pointIndex]);
                i++;
            }
        }
    }

    return trianglePoints;
}

Point vertexToScreen(Point3D vertex, Point3D camera_pos, int width, int height) {
    float x = vertex.x - camera_pos.x, y = vertex.y - camera_pos.y, z = vertex.z - camera_pos.z;
    
    if (z < 0.0f) z = 0.0f;

    float fovScale = 1.0f;
    float projectedX = (x / z) * fovScale;
    float projectedY = (y / z) * fovScale;

    float screenHeight_world = 2.0f;
    float pixelsPerWorldUnit = height / screenHeight_world;

    Point pixelOffset = {projectedX * pixelsPerWorldUnit, projectedY * pixelsPerWorldUnit};
    return {width / 2 + pixelOffset.x, height / 2 - pixelOffset.y};
}

Triangle projectTriangle(Triangle3D tri, Point3D camera_pos, int width, int height) {
    return {
        vertexToScreen(tri.a, camera_pos, width, height),
        vertexToScreen(tri.b, camera_pos, width, height),
        vertexToScreen(tri.c, camera_pos, width, height)
    };
}

bool insideTriangle(Triangle triangle, Point p) {
    Point a = triangle.a;
    Point b = triangle.b;
    Point c = triangle.c;

    Point ap = {p.x - a.x, p.y - a.y};
    Point ab = {b.x - a.x, b.y - a.y};
    Point abperp = {ab.y, -ab.x};
    float ab_dot = ap.x * abperp.x + ap.y * abperp.y;

    Point bp = {p.x - b.x, p.y - b.y};
    Point bc = {c.x - b.x, c.y - b.y};
    Point bcperp = {bc.y, -bc.x};
    float bc_dot = bp.x * bcperp.x + bp.y * bcperp.y;

    Point cp = {p.x - c.x, p.y - c.y};
    Point ca = {a.x - c.x, a.y - c.y};
    Point caperp = {ca.y, -ca.x};
    float ca_dot = cp.x * caperp.x + cp.y * caperp.y;

    if (ab_dot >= 0 && bc_dot >= 0 && ca_dot >= 0) {
        return true;
    } else {
        return false;
    }
}

void drawTriangle(std::vector<uint32_t>& array, Triangle triangle, int width, int height, rgba rgba) {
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
                array[y * width + x] = (rgba.r << 24) | (rgba.g << 16) | (rgba.b << 8) | rgba.a;
            }
        }
    }
}

void yawTransform(Point3D& point, float yaw) {
    glm::vec3 ihat = { std::cos(yaw), 0.0f, std::sin(yaw) };
    glm::vec3 jhat = { 0.0f, 1.0f, 0.0f };
    glm::vec3 khat = { -std::sin(yaw), 0.0f, std::cos(yaw) };

    glm::vec3 rotated = {ihat * static_cast<float>(point.x) + jhat * static_cast<float>(point.y) + khat * static_cast<float>(point.z)};
    
    point = {static_cast<float>(rotated.x), static_cast<float>(rotated.y), static_cast<float>(rotated.z)};
}

void blur(std::vector<uint32_t>& array, int pass_size, int iterations, int width, int height) {
    for (int i = 0; i < iterations; ++i) {
        std::vector<uint32_t> source = array;
        
        int pass_twidth = pass_size * 2 + 1;
        int pass_tPixelCount = pass_twidth * pass_twidth;

        for (int y = pass_size; y < height - pass_size; ++y) {
            for (int x = pass_size; x < width - pass_size; ++x) {
                uint32_t sum_r = 0, sum_g = 0, sum_b = 0, sum_a = 0;

                for (int ky = -pass_size; ky <= pass_size; ++ky) {
                    for (int kx = -pass_size; kx <= pass_size; ++kx) {
                        uint32_t pixel = source[(y + ky) * width + (x + kx)];

                        sum_r += (pixel >> 24) & 0xFF;
                        sum_g += (pixel >> 16) & 0xFF;
                        sum_b += (pixel >> 8)  & 0xFF;
                        sum_a += pixel & 0xFF;
                    }
                }

                uint32_t avg_r = sum_r / pass_tPixelCount;
                uint32_t avg_g = sum_g / pass_tPixelCount;
                uint32_t avg_b = sum_b / pass_tPixelCount;
                uint32_t avg_a = sum_a / pass_tPixelCount;

                array[y * width + x] = (avg_r << 24) | (avg_g << 16) | (avg_b << 8) | avg_a;
            }
        }
    }
}

int main() {
    const int width = 1455, height = 836;
    Point3D camera_pos = {0, 0, -3};

    std::vector<uint32_t> buffer(width * height);

    SDL_Init(SDL_INIT_VIDEO);
    SDL_Window* window = SDL_CreateWindow("teapot of doom", width, height, 0);
    SDL_Renderer* renderer = SDL_CreateRenderer(window, nullptr);
    SDL_SetRenderVSync(renderer, 1);
    SDL_Texture* texture = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_RGBA8888, SDL_TEXTUREACCESS_STREAMING, width, height);

    std::ifstream file("models/cow.obj"); // cow, cube, pumpkin, skull, teapot, teddy
    if (!file) {
        std::cerr << "could not open .obj\n";
        return 1;
    }
    std::stringstream objbuffer;
    objbuffer << file.rdbuf();
    std::vector<Point3D> points = LoadObjFile(objbuffer.str());

    Uint64 last = SDL_GetPerformanceCounter();
    Uint64 freq = SDL_GetPerformanceFrequency();

    bool running = true;
    SDL_Event event;
    while (running) {
        while (SDL_PollEvent(&event)) {
            if (event.type == SDL_EVENT_QUIT) running = false;
        }
        std::fill(buffer.begin(), buffer.end(), 0);

        Uint64 now = SDL_GetPerformanceCounter();
        double delta = (double)(now - last) / (double)freq;
        last = now;

        float movement_speed = 2.0f;

        const bool* keyState = SDL_GetKeyboardState(NULL);
        if (keyState[SDL_SCANCODE_W]) {
            camera_pos.z += movement_speed * delta;
        }
        if (keyState[SDL_SCANCODE_A]) {
            camera_pos.x -= movement_speed * delta;
        }
        if (keyState[SDL_SCANCODE_S]) {
            camera_pos.z -= movement_speed * delta;
        }
        if (keyState[SDL_SCANCODE_D]) {
            camera_pos.x += movement_speed * delta;
        }
        if (keyState[SDL_SCANCODE_R]) {
            camera_pos.y += movement_speed * delta;
        }
        if (keyState[SDL_SCANCODE_F]) {
            camera_pos.y -= movement_speed * delta;
        }

        for (int i = 0; i < points.size(); i += 3) {
            Triangle3D triangle;
            triangle = {points[i], points[i+1], points[i+2]};
            drawTriangle(buffer, projectTriangle(triangle, camera_pos, width, height), width, height, {i * 62 % 220, i * 30 % 170, i * 90 % 130, 255});
        }

        for (int i = 0; i < points.size(); ++i) {
            yawTransform(points[i], 0.01f);
        }

        // blur(buffer, 8, 2, width, height);

        SDL_UpdateTexture(texture, nullptr, buffer.data(), width * sizeof(uint32_t));

        SDL_RenderClear(renderer);
        SDL_RenderTexture(renderer, texture, nullptr, nullptr);
        SDL_RenderPresent(renderer);
    }

    SDL_DestroyTexture(texture);
    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);
    SDL_Quit();

    return 0;
}