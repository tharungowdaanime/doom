#ifndef GAME_H
#define GAME_H

#include <stdint.h>
#include <stdbool.h>

#define SCREEN_W     960
#define SCREEN_H     600
#define MAP_W        12
#define MAP_H        12
#define TEX_SIZE     64
#define NUM_TEXTURES 3

typedef struct {
    float x;
    float y;
    float angle;     /* radians: 0 = +X, PI/2 = +Y */
    float move_speed;
    float rot_speed;
} Player;

typedef struct {
    bool running;
    bool view_3d;
    uint32_t framebuffer[SCREEN_W * SCREEN_H];
    float zbuffer[SCREEN_W];
    uint32_t textures[NUM_TEXTURES][TEX_SIZE * TEX_SIZE];
    int map[MAP_W * MAP_H];
    Player player;
} Game;

void game_init(Game *game);
void game_update(Game *game, float dt, const bool *keys);
void game_render(Game *game);

#endif