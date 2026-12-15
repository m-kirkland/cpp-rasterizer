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

struct Point {
    float x, y;
};

struct Line {
    Point a, b;
};

struct Triangle {
    Point a, b, c;
};

struct Vertex {
    float x, y, z;
};

struct Triangle3D {
    Vertex a, b, c;
};

struct rgba {
    int r, g, b, a;
};

// Highly inefficient and incomplete obj parser
std::vector<Vertex> LoadObjFile(const std::string& objString) {
    std::vector<Vertex> allPoints;
    std::vector<Vertex> trianglePoints; // each set of 3 points is a triangle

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

Point vertexToScreen(Vertex vertex, Vertex camera_pos, int width, int height) {
    // Push the vertex forward in front of the camera so z > 0
    float x = vertex.x - camera_pos.x, y = vertex.y - camera_pos.y, z = vertex.z - camera_pos.z;
    
    // Prevent division by zero or rendering behind the camera
    if (z <= 0.1f) z = 0.1f;

    float fovScale = 1.0f;
    float projectedX = (x / z) * fovScale;
    float projectedY = (y / z) * fovScale;

    float screenHeight_world = 5.0f;
    float pixelsPerWorldUnit = height / screenHeight_world;

    Point pixelOffset = {projectedX * pixelsPerWorldUnit, projectedY * pixelsPerWorldUnit};
    return {width / 2 + pixelOffset.x, height / 2 - pixelOffset.y};
}

Triangle projectTriangle(Triangle3D tri, Vertex camera_pos, int width, int height) {
    return {
        vertexToScreen(tri.a, camera_pos, width, height),
        vertexToScreen(tri.b, camera_pos, width, height),
        vertexToScreen(tri.c, camera_pos, width, height)
    };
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

// void FXAA(std::vector<uint32_t>& array, int width, int height) {
//     for (int y = 0; y < height; ++y) {
//         for (int x = 0; x < width; ++x) {
//             uint32_t p = array[y * width + x];
//             uint8_t r = (p >> 24) & 0xFF;
//             uint8_t g = (p >> 16) & 0xFF;
//             uint8_t b = (p >> 8)  & 0xFF;
//             uint8_t a = p & 0xFF;
//             int left = y * width + std::clamp(x - 1, 0, width - 1);
//             int right = y * width + std::clamp(x + 1, 0, width - 1);
//             array[left] = (r/2 << 24) | (g/2 << 16) | (b/2 << 8) | a;
//             array[right] = (r/2 << 24) | (g/2 << 16) | (b/2 << 8) | a;
//         }
//     }
// }

int main() {
    const int width = 768, height = 512;
    Vertex camera_pos = {0, 1, -3};

    std::vector<uint32_t> buffer(width * height);

    // 2. Initialize SDL, Window, Renderer, and Streaming Texture
    SDL_Init(SDL_INIT_VIDEO);
    SDL_Window* window = SDL_CreateWindow("teapot of doom", width, height, 0);
    SDL_Renderer* renderer = SDL_CreateRenderer(window, nullptr);
    SDL_SetRenderVSync(renderer, 1);
    SDL_Texture* texture = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_RGBA8888, SDL_TEXTUREACCESS_STREAMING, width, height);

    std::ifstream file("models/skull.obj");
    if (!file) {
        std::cerr << "could not open .obj\n";
        return 1;
    }
    std::stringstream objbuffer;
    objbuffer << file.rdbuf();   // read the whole file
    std::vector<Vertex> points = LoadObjFile(objbuffer.str());

    bool running = true;
    SDL_Event event;
    while (running) {
        while (SDL_PollEvent(&event)) {
            if (event.type == SDL_EVENT_QUIT) running = false;
        }
        std::fill(buffer.begin(), buffer.end(), 0);

        const bool* keyState = SDL_GetKeyboardState(NULL);
        if (keyState[SDL_SCANCODE_W]) {
            camera_pos.z += 0.02f;
        }
        if (keyState[SDL_SCANCODE_A]) {
            camera_pos.x -= 0.02f;
        }
        if (keyState[SDL_SCANCODE_S]) {
            camera_pos.z -= 0.02f;
        }
        if (keyState[SDL_SCANCODE_D]) {
            camera_pos.x += 0.02f;
        }
        if (keyState[SDL_SCANCODE_Q]) {
            camera_pos.y += 0.02f;
        }
        if (keyState[SDL_SCANCODE_E]) {
            camera_pos.y -= 0.02f;
        }

        for (int i = 0; i < points.size(); i += 3) {
            Triangle3D triangle;
            triangle = {points[i], points[i+1], points[i+2]};
            drawTriangle(buffer, projectTriangle(triangle, camera_pos, width, height), width, height, {i * 62 % 220, i * 30 % 170, i * 90 % 130, 255});
        }

        // FXAA(buffer, width, height);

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