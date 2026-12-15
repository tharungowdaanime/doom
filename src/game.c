#include "game.h"
#include <math.h>
#include <string.h>

#define TWO_PI 6.283185307179586f

static const int INITIAL_MAP[MAP_W * MAP_H] = {
    1,1,1,1,1,1,1,1,1,1,1,1,
    1,0,0,0,0,0,0,0,0,0,0,1,
    1,0,0,1,1,0,0,0,1,0,0,1,
    1,0,0,1,0,0,0,0,1,0,0,1,
    1,0,0,0,0,0,2,0,0,0,0,1,
    1,0,0,0,0,0,0,0,0,0,0,1,
    1,0,1,0,0,0,0,0,0,1,0,1,
    1,0,1,0,0,0,0,0,0,0,0,1,
    1,0,0,0,0,0,0,0,0,0,0,1,
    1,0,0,0,0,1,1,0,0,0,0,1,
    1,0,0,0,0,0,0,0,0,0,0,1,
    1,1,1,1,1,1,1,1,1,1,1,1
};

static float wrap_angle(float a) {
    while (a < 0.0f) {
        a += TWO_PI;
    }
    while (a >= TWO_PI) {
        a -= TWO_PI;
    }
    return a;
}

static bool is_wall(const Game *game,int gx, int gy) {
    if (gx < 0 || gy < 0 || gx>= MAP_W ||gy >= MAP_H) {
        return true;
    }
    return (game->map[gy*MAP_W + gx] != 0);
}

static void put_pixel(Game *game, int x, int y, uint32_t argb) {
    if (x<0|| y<0 ||x>= SCREEN_W || y >= SCREEN_H) {
        return;
    }
    game->framebuffer[y * SCREEN_W + x] = argb;
}

static void draw_rect(Game *game, int rx, int ry, int rw, int rh, uint32_t argb) {
    for (int y = ry; y< ry +rh; y++) {
        for (int x = rx; x < rx + rw; x++) {
            put_pixel(game,x, y, argb);
        }
    }
}

void game_init(Game *game) {
    memset(game, 0, sizeof(*game));
    game->running = true;
    memcpy(game->map, INITIAL_MAP, sizeof(INITIAL_MAP));
    game->player.x = 2.5f;
    game->player.y = 2.5f;
    game->player.angle = 0.0f;
    game->player.move_speed = 3.5f;
    game->player.rot_speed = 2.4f;
}

void game_update(Game *game, float dt, const bool *keys) {
    if (dt > 0.05f) {
        dt = 0.05f;
    }
    enum { K_W, K_S, K_A, K_D, K_LEFT, K_RIGHT };

    if (keys[K_LEFT]){
        game->player.angle = wrap_angle(game->player.angle - game->player.rot_speed * dt);
    }
    if (keys[K_RIGHT]){
        game->player.angle = wrap_angle(game->player.angle + game->player.rot_speed * dt);
    }

    float dx = cosf(game->player.angle);
    float dy = sinf(game->player.angle);
    float strafe_x = -dy;
    float strafe_y = dx;

    float move_x = 0.0f;
    float move_y = 0.0f;

    if (keys[K_W]){ move_x += dx; move_y += dy; }
    if (keys[K_S]){ move_x -= dx; move_y -= dy; }
    if (keys[K_A]){ move_x -= strafe_x; move_y -= strafe_y; }
    if (keys[K_D]){ move_x += strafe_x; move_y += strafe_y; }

    float len = sqrtf(move_x * move_x + move_y * move_y);

    if (len > 0.0001f) {
        move_x = (move_x / len) * (game->player.move_speed * dt);
        move_y = (move_y / len) * (game->player.move_speed * dt);
    }

    float next_x = game->player.x + move_x;
    if (!is_wall(game, (int)next_x, (int)game->player.y)) {
        game->player.x = next_x;
    }

    float next_y = game->player.y + move_y;
    if (!is_wall(game, (int)game->player.x, (int)next_y)) {
        game->player.y = next_y;
    }
}

void game_render_debug_2d(Game *game) {
    const int tile = 44;
    const int ox = 40;
    const int oy = 40;

    for (int y = 0; y < SCREEN_W * SCREEN_H; y++) {
        game->framebuffer[y] = 0xFF14161A;
    }

    for (int gy = 0; gy < MAP_H; gy++) {
        for (int gx = 0; gx < MAP_W; gx++) {
            int cell = game->map[gy * MAP_W + gx];
            uint32_t color = (cell == 0) ? 0xFF23272F : (cell == 2 ? 0xFF9B4444 : 0xFF5A6577);
            draw_rect(game, ox + gx * tile, oy + gy * tile, tile - 2, tile - 2, color);
        }
    }

    int px = ox + (int)(game->player.x * tile);
    int py = oy + (int)(game->player.y * tile);
    draw_rect(game, px - 5, py - 5, 10, 10, 0xFFFACC15);

    for (int i = 0; i < 28; i++) {
        int lx = px + (int)(cosf(game->player.angle) * i);
        int ly = py + (int)(sinf(game->player.angle) * i);
        put_pixel(game, lx, ly, 0xFF38BDF8);
    }
}