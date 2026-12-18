#include <SDL3/SDL.h>
#include <stdio.h>
#include "game.h"
#include "audio.h"

#define MOUSE_SENSITIVITY 0.0024f

int main(void) {
    if (!SDL_Init(SDL_INIT_VIDEO)) {
        fprintf(stderr, "SDL_Init failed: %s\n", SDL_GetError());
        return 1;
    }

    audio_init();

    SDL_Window *window = SDL_CreateWindow("Doom Raycaster", SCREEN_W, SCREEN_H, 0);
    if (!window) {
        fprintf(stderr, "SDL_CreateWindow failed: %s\n", SDL_GetError());
        audio_shutdown();
        SDL_Quit();
        return 1;
    }

    SDL_Renderer *renderer = SDL_CreateRenderer(window, NULL);
    if (!renderer) {
        fprintf(stderr, "SDL_CreateRenderer failed: %s\n", SDL_GetError());
        SDL_DestroyWindow(window);
        audio_shutdown();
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
        audio_shutdown();
        SDL_Quit();
        return 1;
    }

    bool mouse_look = true;
    SDL_SetWindowRelativeMouseMode(window, mouse_look);

    Game game;
    game_init(&game);

    bool keys[6] = { false };
    uint64_t last_counter = SDL_GetPerformanceCounter();
    double freq = (double)SDL_GetPerformanceFrequency();
    float title_timer = 0.0f;

    while (game.running) {
        bool fire_pressed = false;
        bool interact_pressed = false;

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
                if (pressed && sc == SDL_SCANCODE_E) interact_pressed = true;
                if (pressed && sc == SDL_SCANCODE_R) game_init(&game);
                if (pressed && sc == SDL_SCANCODE_M) {
                    mouse_look = !mouse_look;
                    SDL_SetWindowRelativeMouseMode(window, mouse_look && game.view_3d && !game.game_over && !game.victory);
                }
            } else if (event.type == SDL_EVENT_MOUSE_MOTION) {
                if (mouse_look && game.view_3d && !game.game_over && !game.victory) {
                    game_turn(&game, event.motion.xrel * MOUSE_SENSITIVITY);
                }
            } else if (event.type == SDL_EVENT_MOUSE_BUTTON_DOWN) {
                if (event.button.button == SDL_BUTTON_LEFT && game.view_3d && !game.game_over && !game.victory) {
                    fire_pressed = true;
                }
            }
        }

        bool want_relative = mouse_look && game.view_3d && !game.game_over && !game.victory;
        if (SDL_GetWindowRelativeMouseMode(window) != want_relative) {
            SDL_SetWindowRelativeMouseMode(window, want_relative);
        }

        uint64_t now = SDL_GetPerformanceCounter();
        float dt = (float)((double)(now - last_counter) / freq);
        last_counter = now;

        game_update(&game, dt, keys, fire_pressed, interact_pressed);
        game_render(&game);

        title_timer += dt;
        if (title_timer >= 0.25f) {
            title_timer = 0.0f;
            char title[128];
            const char *status = game.victory ? " | VICTORY (R to restart)"
                               : (game.game_over ? " | GAME OVER (R to restart)" : "");
            snprintf(title, sizeof(title), "Doom Raycaster | HP: %d | Ammo: %d%s",
                     game.player.hp, game.player.ammo, status);
            SDL_SetWindowTitle(window, title);
        }

        SDL_UpdateTexture(texture, NULL, game.framebuffer, SCREEN_W * (int)sizeof(uint32_t));
        SDL_RenderClear(renderer);
        SDL_RenderTexture(renderer, texture, NULL, NULL);
        SDL_RenderPresent(renderer);
    }

    SDL_SetWindowRelativeMouseMode(window, false);
    SDL_DestroyTexture(texture);
    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);
    audio_shutdown();
    SDL_Quit();
    return 0;
}