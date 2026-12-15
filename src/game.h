#ifndef GAME_H

#define GAME_H

#include <stdint.h>
#include <stdbool.h>

#define SCREEN_W 960
#define SCREEN_H 600
#define MAP_W 12
#define MAP_H 12

typedef struct{
    float x;
    float y;
    float angle;
    float move_speed;
    float rot_speed;
}Player;


typedef struct {
    bool running;
    uint32_t framebuffer[SCREEN_W*SCREEN_H];
    int map[MAP_W*MAP_H];
    Player player;
} Game;

void game_init(Game *game);
void game_update(Game *gmae,float dt,const bool *keys);
void game_render_debug_2d(Game *game);




#endif 
