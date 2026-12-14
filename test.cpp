#include <SDL2/SDL.h>
#include <vector>
#include <cstdint>

int main(int argc, char* argv[]) {
    int width = 640;
    int height = 480;

    // 1. Create a 1D buffer (RGBA8888 format: 4 bytes per pixel)
    std::vector<uint32_t> buffer(width * height);
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            uint8_t r = x % 256;
            uint8_t g = y % 256;
            uint8_t b = 128;
            uint8_t a = 255;
            buffer[y * width + x] = (r << 24) | (g << 16) | (b << 8) | a;
        }
    }

    // 2. Initialize SDL, Window, Renderer, and Streaming Texture
    SDL_Init(SDL_INIT_VIDEO);
    SDL_Window* window = SDL_CreateWindow("SDL2 1D Matrix", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, width, height, 0);
    SDL_Renderer* renderer = SDL_CreateRenderer(window, -1, SDL_RENDERER_ACCELERATED);
    SDL_Texture* texture = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_RGBA8888, SDL_TEXTUREACCESS_STREAMING, width, height);

    // 3. Upload 1D buffer to the GPU texture
    // Pitch = number of bytes in a single row (width * 4 bytes for RGBA)
    SDL_UpdateTexture(texture, nullptr, buffer.data(), width * sizeof(uint32_t));

    // 4. Event loop to keep window responsive
    bool running = true;
    SDL_Event event;
    while (running) {
        while (SDL_PollEvent(&event)) {
            if (event.type == SDL_QUIT) running = false;
        }

        SDL_RenderClear(renderer);
        SDL_RenderCopy(renderer, texture, nullptr, nullptr);
        SDL_RenderPresent(renderer);
    }

    // 5. Cleanup
    SDL_DestroyTexture(texture);
    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);
    SDL_Quit();

    return 0;
}
