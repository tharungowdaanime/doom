#include <SDL3/SDL.h>
#include <stdio.h>
#include "game.h"

int main(void) {
    if (!SDL_Init(SDL_INIT_VIDEO)) {
        fprintf(stderr, "SDL_Init failed: %s\n", SDL_GetError());
        return 1;
    }

    SDL_Window *window = SDL_CreateWindow("Doom Raycaster - Phase 4", SCREEN_W, SCREEN_H, 0);
    if (!window) {
        fprintf(stderr, "SDL_CreateWindow failed: %s\n", SDL_GetError());
        SDL_Quit();
        return 1;
    }

    SDL_Renderer *renderer = SDL_CreateRenderer(window, NULL);
    if (!renderer) {
        fprintf(stderr, "SDL_CreateRenderer failed: %s\n", SDL_GetError());
        SDL_DestroyWindow(window);
        SDL_Quit();
        return 1;
    }

    SDL_Texture *texture = SDL_CreateTexture(
        renderer,
        SDL_PIXELFORMAT_ARGB8888,
        SDL_TEXTUREACCESS_STREAMING,
        SCREEN_W,
        SCREEN_H
    );
    if (!texture) {
        fprintf(stderr, "SDL_CreateTexture failed: %s\n", SDL_GetError());
        SDL_DestroyRenderer(renderer);
        SDL_DestroyWindow(window);
        SDL_Quit();
        return 1;
    }

    Game game;
    game_init(&game);

    bool keys[6] = { false };
    uint64_t last_counter = SDL_GetPerformanceCounter();
    double freq = (double)SDL_GetPerformanceFrequency();

    while (game.running) {
        bool fire_pressed = false;
        SDL_Event event;
        while (SDL_PollEvent(&event)) {
            if (event.type == SDL_EVENT_QUIT) {
                game.running = false;
            } else if (event.type == SDL_EVENT_KEY_DOWN || event.type == SDL_EVENT_KEY_UP) {
                bool pressed = (event.type == SDL_EVENT_KEY_DOWN);
                SDL_Scancode sc = event.key.scancode;
                if (sc == SDL_SCANCODE_ESCAPE) game.running = false;
                if (sc == SDL_SCANCODE_W) keys[0] = pressed;
                if (sc == SDL_SCANCODE_S) keys[1] = pressed;
                if (sc == SDL_SCANCODE_A) keys[2] = pressed;
                if (sc == SDL_SCANCODE_D) keys[3] = pressed;
                if (sc == SDL_SCANCODE_LEFT) keys[4] = pressed;
                if (sc == SDL_SCANCODE_RIGHT) keys[5] = pressed;
                if (pressed && sc == SDL_SCANCODE_TAB) game.view_3d = !game.view_3d;
                if (pressed && sc == SDL_SCANCODE_SPACE) fire_pressed = true;
            }
        }

        uint64_t now = SDL_GetPerformanceCounter();
        float dt = (float)((double)(now - last_counter) / freq);
        last_counter = now;

        game_update(&game, dt, keys, fire_pressed);
        game_render(&game);

        SDL_UpdateTexture(texture, NULL, game.framebuffer, SCREEN_W * (int)sizeof(uint32_t));
        SDL_RenderClear(renderer);
        SDL_RenderTexture(renderer, texture, NULL, NULL);
        SDL_RenderPresent(renderer);
    }

    SDL_DestroyTexture(texture);
    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);
    SDL_Quit();
    return 0;
}