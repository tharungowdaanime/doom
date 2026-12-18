#ifndef GAME_H
#define GAME_H

#include <stdint.h>
#include <stdbool.h>

#define SCREEN_W     960
#define SCREEN_H     600
#define MAP_W        12
#define MAP_H        12
#define TEX_SIZE     64
#define NUM_TEXTURES 4
#define MAX_SPRITES  16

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
    float angle;
    float move_speed;
    float rot_speed;
    int hp;
    int ammo;
    float fire_cooldown;
    float recoil;
    float bob_phase;
    float damage_flash;
} Player;

typedef struct {
    bool running;
    bool view_3d;
    bool game_over;
    bool victory;
    uint32_t framebuffer[SCREEN_W * SCREEN_H];
    float zbuffer[SCREEN_W];
    uint32_t textures[NUM_TEXTURES][TEX_SIZE * TEX_SIZE];
    Sprite sprites[MAX_SPRITES];
    int sprite_count;
    int map[MAP_W * MAP_H];
    bool door_open[MAP_W * MAP_H];
    Player player;
} Game;

void game_init(Game *game);
bool game_load_map(Game *game, const char *path);
void game_turn(Game *game, float delta_angle);
void game_update(Game *game, float dt, const bool *keys, bool fire_pressed, bool interact_pressed);
void game_render(Game *game);

#endif