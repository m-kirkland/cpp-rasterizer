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
    uint8_t r, g, b, a;
};

struct camera {
    Point3D pos;
    float yaw, pitch, roll;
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

Point vertexToScreen(Point3D vertex, camera camera, int width, int height) {
    float x = vertex.x - camera.pos.x;
    float y = vertex.y - camera.pos.y;
    float z = vertex.z - camera.pos.z;

    float yaw = camera.yaw;
    float pitch = camera.pitch;

    float cosY = std::cos(yaw), sinY = std::sin(yaw);
    float rx = x * cosY - z * sinY;
    float rz = x * sinY + z * cosY;

    float cosP = std::cos(-pitch), sinP = std::sin(-pitch);
    float ry = y * cosP - rz * sinP;
    float final_z = y * sinP + rz * cosP;

    if (final_z < 0.0f) final_z = 0.0f;

    float pixelsPerWorldUnit = height / 2.0f;
    return {
        width / 2.0f + (rx / final_z) * pixelsPerWorldUnit,
        height / 2.0f - (ry / final_z) * pixelsPerWorldUnit
    };
}


Triangle projectTriangle(Triangle3D tri, camera camera, int width, int height) {
    return {
        vertexToScreen(tri.a, camera, width, height),
        vertexToScreen(tri.b, camera, width, height),
        vertexToScreen(tri.c, camera, width, height)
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

void yawTransform(Point3D& point, Point3D pivot, float yaw) {
    glm::vec3 ihat = { std::cos(yaw), 0.0f, std::sin(yaw) };
    glm::vec3 jhat = { 0.0f, 1.0f, 0.0f };
    glm::vec3 khat = { -std::sin(yaw), 0.0f, std::cos(yaw) };

    glm::vec3 rotated = {ihat * static_cast<float>(point.x - pivot.x) + jhat * static_cast<float>(point.y - pivot.y) + khat * static_cast<float>(point.z - pivot.z)};
    
    point = {static_cast<float>(rotated.x + pivot.x), static_cast<float>(rotated.y + pivot.y), static_cast<float>(rotated.z + pivot.z)};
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
    camera camera = {camera_pos, 0.0f, 0.0f, 0.0f};
    float movement_speed = 2.0f;
    float look_speed = 0.01f;

    std::vector<uint32_t> buffer(width * height);

    SDL_Init(SDL_INIT_VIDEO);
    SDL_Window* window = SDL_CreateWindow("teapot of doom", width, height, 0);
    SDL_Renderer* renderer = SDL_CreateRenderer(window, nullptr);
    SDL_SetRenderVSync(renderer, 1);
    SDL_Texture* texture = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_RGBA8888, SDL_TEXTUREACCESS_STREAMING, width, height);

    std::ifstream file("models/teapot.obj"); // cow, cube, pumpkin, skull, teapot, teddy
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
        float mouse_dx = 0.0f;
        float mouse_dy = 0.0f;

        SDL_SetHint(SDL_HINT_MOUSE_RELATIVE_MODE_CENTER, "1");
        SDL_SetWindowRelativeMouseMode(window, true);

        while (SDL_PollEvent(&event)) {
            switch (event.type) {
                case SDL_EVENT_MOUSE_MOTION:
                    mouse_dx += event.motion.xrel;
                    mouse_dy += event.motion.yrel;
                    break;

                case SDL_EVENT_QUIT:
                    running = false;
                    break;
            }
        }
        std::fill(buffer.begin(), buffer.end(), 0);

        Uint64 now = SDL_GetPerformanceCounter();
        double delta = (double)(now - last) / (double)freq;
        last = now;

        camera.yaw += mouse_dx * look_speed;
        camera.pitch += mouse_dy * look_speed;
        
        float forward_x = std::sin(camera.yaw);
        float forward_z = std::cos(camera.yaw);
        float right_x = std::cos(camera.yaw);
        float right_z = -std::sin(camera.yaw);

        float speed = movement_speed * delta;
        const bool* keyState = SDL_GetKeyboardState(NULL);
        if (keyState[SDL_SCANCODE_W]) { camera.pos.x += forward_x * speed; camera.pos.z += forward_z * speed; }
        if (keyState[SDL_SCANCODE_S]) { camera.pos.x -= forward_x * speed; camera.pos.z -= forward_z * speed; }
        if (keyState[SDL_SCANCODE_D]) { camera.pos.x += right_x * speed; camera.pos.z += right_z * speed; }
        if (keyState[SDL_SCANCODE_A]) { camera.pos.x -= right_x * speed; camera.pos.z -= right_z * speed; }
        if (keyState[SDL_SCANCODE_R]) { camera.pos.y += speed; }
        if (keyState[SDL_SCANCODE_F]) { camera.pos.y -= speed; }
        if (keyState[SDL_SCANCODE_ESCAPE]) { running = false; }

        Point3D object_pos = {0, 0, 0};
        for (int i = 0; i < points.size(); i += 3) {
            Triangle3D triangle;
            triangle = {points[i], points[i+1], points[i+2]};
            drawTriangle(buffer, projectTriangle(triangle, camera, width, height), width, height, {static_cast<uint8_t>(i * 62 % 220), static_cast<uint8_t>(i * 30 % 170), static_cast<uint8_t>(i * 90 % 130), 255});
        }

        for (int i = 0; i < points.size(); ++i) {
            yawTransform(points[i], object_pos, 0.01f);
        }
    
        // blur(buffer, 2, 2, width, height);

        SDL_UpdateTexture(texture, nullptr, buffer.data(), width * sizeof(uint32_t));

        SDL_RenderClear(renderer);
        SDL_RenderTexture(renderer, texture, nullptr, nullptr);
        SDL_RenderPresent(renderer);
    }

    SDL_SetWindowRelativeMouseMode(window, false);

    SDL_DestroyTexture(texture);
    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);
    SDL_Quit();

    return 0;
}