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
#define MAX_SPRITES  8

typedef enum {
    SPRITE_ENEMY = 0,
    SPRITE_PICKUP = 1
} SpriteKind;

typedef struct {
    float x;
    float y;
    SpriteKind kind;
    int hp;
    bool alive;
    float anim_timer;
} Sprite;

typedef struct {
    float x;
    float y;
    float angle;     /* radians: 0 = +X, PI/2 = +Y */
    float move_speed;
    float rot_speed;
    int hp;
    int ammo;
    float fire_cooldown;
    float recoil;
    float bob_phase;
} Player;

typedef struct {
    bool running;
    bool view_3d;
    uint32_t framebuffer[SCREEN_W * SCREEN_H];
    float zbuffer[SCREEN_W];
    uint32_t textures[NUM_TEXTURES][TEX_SIZE * TEX_SIZE];
    Sprite sprites[MAX_SPRITES];
    int sprite_count;
    int map[MAP_W * MAP_H];
    Player player;
} Game;

void game_init(Game *game);
void game_update(Game *game, float dt, const bool *keys, bool fire_pressed);
void game_render(Game *game);

#endif