#include "game.h"
#include "audio.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

#define TWO_PI 6.283185307179586f

static const int FALLBACK_MAP[MAP_W * MAP_H] = {
    1,1,1,1,1,1,1,1,1,1,1,1,
    1,0,0,0,1,0,0,0,0,0,0,1,
    1,0,0,0,3,0,0,1,1,0,0,1,
    1,0,0,0,1,0,0,1,0,0,0,1,
    1,1,3,1,1,0,0,0,0,2,0,1,
    1,0,0,0,0,0,0,0,0,0,0,1,
    1,0,1,0,0,0,0,0,0,1,0,1,
    1,0,1,0,0,0,0,0,0,0,0,1,
    1,0,0,0,0,0,3,1,1,1,1,1,
    1,0,0,0,0,0,1,0,0,0,0,1,
    1,0,0,0,0,0,1,0,0,0,0,1,
    1,1,1,1,1,1,1,1,1,1,1,1
};

static float wrap_angle(float a) {
    while (a < 0.0f) a += TWO_PI;
    while (a >= TWO_PI) a -= TWO_PI;
    return a;
}

static bool is_solid(const Game *game, int gx, int gy) {
    if (gx < 0 || gy < 0 || gx >= MAP_W || gy >= MAP_H) {
        return true;
    }
    int idx = gy * MAP_W + gx;
    int cell = game->map[idx];
    if (cell == 0) return false;
    if (cell == 3 && game->door_open[idx]) return false;
    return true;
}

static bool has_line_of_sight(const Game *game, float x0, float y0, float x1, float y1) {
    float dx = x1 - x0;
    float dy = y1 - y0;
    float dist = sqrtf(dx * dx + dy * dy);
    int steps = (int)(dist * 16.0f) + 1;

    for (int i = 1; i < steps; i++) {
        float t = (float)i / (float)steps;
        int gx = (int)(x0 + dx * t);
        int gy = (int)(y0 + dy * t);
        if (is_solid(game, gx, gy)) {
            return false;
        }
    }
    return true;
}

static void put_pixel(Game *game, int x, int y, uint32_t argb) {
    if (x < 0 || x >= SCREEN_W || y < 0 || y >= SCREEN_H) {
        return;
    }
    game->framebuffer[y * SCREEN_W + x] = argb;
}

static void draw_rect(Game *game, int rx, int ry, int rw, int rh, uint32_t argb) {
    for (int y = ry; y < ry + rh; y++) {
        for (int x = rx; x < rx + rw; x++) {
            put_pixel(game, x, y, argb);
        }
    }
}

static uint32_t shade_argb(uint32_t argb, float factor) {
    if (factor < 0.0f) factor = 0.0f;
    if (factor > 1.0f) factor = 1.0f;
    uint32_t a = (argb >> 24) & 0xFFu;
    uint32_t r = (uint32_t)(((argb >> 16) & 0xFFu) * factor);
    uint32_t g = (uint32_t)(((argb >> 8) & 0xFFu) * factor);
    uint32_t b = (uint32_t)((argb & 0xFFu) * factor);
    return (a << 24) | (r << 16) | (g << 8) | b;
}

static float distance_light(float dist) {
    float light = 1.0f / (1.0f + dist * dist * 0.045f);
    if (light < 0.14f) light = 0.14f;
    if (light > 1.0f) light = 1.0f;
    return light;
}

static void generate_textures(Game *game) {
    for (int y = 0; y < TEX_SIZE; y++) {
        for (int x = 0; x < TEX_SIZE; x++) {
            int row = y / 16;
            int brick_x = (x + (row % 2) * 16) % 32;
            bool mortar = (y % 16 == 0) || (brick_x == 0);
            game->textures[0][y * TEX_SIZE + x] = mortar ? 0xFF2B303A : 0xFF7A869A;

            bool trim = (x < 3 || x >= TEX_SIZE - 3 || y < 3 || y >= TEX_SIZE - 3);
            game->textures[1][y * TEX_SIZE + x] = trim ? 0xFF5A1E1E : 0xFFA63A3A;

            bool frame = (x < 5 || x >= TEX_SIZE - 5 || y < 4);
            bool seam = (x == TEX_SIZE / 2 - 1 || x == TEX_SIZE / 2);
            bool stripe = (y > TEX_SIZE - 14) && (((x + y) / 6) % 2 == 0);
            if (frame || seam) {
                game->textures[2][y * TEX_SIZE + x] = 0xFF1F2937;
            } else if (stripe) {
                game->textures[2][y * TEX_SIZE + x] = 0xFFEAB308;
            } else {
                game->textures[2][y * TEX_SIZE + x] = 0xFF64748B;
            }

            bool check = (((x / 8) + (y / 8)) % 2) == 0;
            game->textures[3][y * TEX_SIZE + x] = check ? 0xFF38BDF8 : 0xFF1E293B;
        }
    }
}

static void add_sprite(Game *game, float x, float y, SpriteKind kind) {
    if (game->sprite_count >= MAX_SPRITES) return;
    game->sprites[game->sprite_count++] = (Sprite){
        .x = x,
        .y = y,
        .kind = kind,
        .hp = (kind == SPRITE_ENEMY) ? 3 : 0,
        .alive = true,
        .anim_timer = 0.0f
    };
}

bool game_load_map(Game *game, const char *path) {
    FILE *fp = fopen(path, "r");
    if (!fp) {
        return false;
    }

    memset(game->door_open, 0, sizeof(game->door_open));
    game->sprite_count = 0;

    char line[128];
    int gy = 0;
    while (gy < MAP_H && fgets(line, sizeof(line), fp)) {
        int gx = 0;
        for (int i = 0; line[i] != '\0' && gx < MAP_W; i++) {
            char c = line[i];
            if (c == '\r' || c == '\n' || c == ' ' || c == '\t') continue;

            int idx = gy * MAP_W + gx;
            if (c >= '1' && c <= '3') {
                game->map[idx] = c - '0';
            } else {
                game->map[idx] = 0;
                if (c == '@') {
                    game->player.x = (float)gx + 0.5f;
                    game->player.y = (float)gy + 0.5f;
                } else if (c == 'E') {
                    add_sprite(game, (float)gx + 0.5f, (float)gy + 0.5f, SPRITE_ENEMY);
                } else if (c == 'P') {
                    add_sprite(game, (float)gx + 0.5f, (float)gy + 0.5f, SPRITE_PICKUP);
                }
            }
            gx++;
        }
        if (gx > 0) {
            gy++;
        }
    }

    fclose(fp);
    return gy == MAP_H;
}

void game_init(Game *game) {
    memset(game, 0, sizeof(*game));
    game->running = true;
    game->view_3d = true;
    generate_textures(game);

    game->player.x = 1.5f;
    game->player.y = 1.5f;
    game->player.angle = 0.0f;
    game->player.move_speed = 3.5f;
    game->player.rot_speed = 2.4f;
    game->player.hp = 100;
    game->player.ammo = 24;

    if (!game_load_map(game, "levels/map1.txt")) {
        memcpy(game->map, FALLBACK_MAP, sizeof(FALLBACK_MAP));
        add_sprite(game, 9.5f, 1.5f, SPRITE_ENEMY);
        add_sprite(game, 9.5f, 9.5f, SPRITE_ENEMY);
        add_sprite(game, 4.5f, 6.5f, SPRITE_PICKUP);
        add_sprite(game, 7.5f, 9.5f, SPRITE_PICKUP);
    }
}

static void toggle_door_in_front(Game *game) {
    float dir_x = cosf(game->player.angle);
    float dir_y = sinf(game->player.angle);

    for (float step = 0.6f; step <= 1.7f; step += 0.35f) {
        int gx = (int)(game->player.x + dir_x * step);
        int gy = (int)(game->player.y + dir_y * step);
        if (gx < 0 || gy < 0 || gx >= MAP_W || gy >= MAP_H) continue;

        int idx = gy * MAP_W + gx;
        if (game->map[idx] == 3) {
            if (game->door_open[idx] && (int)game->player.x == gx && (int)game->player.y == gy) {
                return;
            }
            game->door_open[idx] = !game->door_open[idx];
            audio_play(SFX_DOOR);
            return;
        }
    }
}

static void fire_weapon(Game *game) {
    if (game->player.fire_cooldown > 0.0f || game->player.ammo <= 0) {
        return;
    }

    game->player.ammo--;
    game->player.fire_cooldown = 0.25f;
    game->player.recoil = 1.0f;
    audio_play(SFX_SHOOT);

    float dir_x = cosf(game->player.angle);
    float dir_y = sinf(game->player.angle);

    int best_idx = -1;
    float best_dist = 12.0f;

    for (int i = 0; i < game->sprite_count; i++) {
        Sprite *s = &game->sprites[i];
        if (!s->alive || s->kind != SPRITE_ENEMY) {
            continue;
        }
        float vx = s->x - game->player.x;
        float vy = s->y - game->player.y;
        float dist = sqrtf(vx * vx + vy * vy);
        if (dist < 0.2f || dist > best_dist) {
            continue;
        }

        float dot = (vx / dist) * dir_x + (vy / dist) * dir_y;
        if (dot > 0.975f && dist < game->zbuffer[SCREEN_W / 2] &&
            has_line_of_sight(game, game->player.x, game->player.y, s->x, s->y)) {
            best_dist = dist;
            best_idx = i;
        }
    }

    if (best_idx >= 0) {
        game->sprites[best_idx].hp--;
        audio_play(SFX_HIT);
        if (game->sprites[best_idx].hp <= 0) {
            game->sprites[best_idx].alive = false;
        }
    }
}

void game_turn(Game *game, float delta_angle) {
    if (game->game_over || game->victory) {
        return;
    }
    game->player.angle = wrap_angle(game->player.angle + delta_angle);
}

void game_update(Game *game, float dt, const bool *keys, bool fire_pressed, bool interact_pressed) {
    if (dt > 0.05f) {
        dt = 0.05f;
    }
    if (game->game_over || game->victory) {
        return;
    }

    enum { K_W, K_S, K_A, K_D, K_LEFT, K_RIGHT };

    if (game->player.fire_cooldown > 0.0f) {
        game->player.fire_cooldown -= dt;
        if (game->player.fire_cooldown < 0.0f) game->player.fire_cooldown = 0.0f;
    }
    if (game->player.recoil > 0.0f) {
        game->player.recoil -= dt * 5.0f;
        if (game->player.recoil < 0.0f) game->player.recoil = 0.0f;
    }
    if (game->player.damage_flash > 0.0f) {
        game->player.damage_flash -= dt * 2.5f;
        if (game->player.damage_flash < 0.0f) game->player.damage_flash = 0.0f;
    }

    if (keys[K_LEFT]) {
        game->player.angle = wrap_angle(game->player.angle - game->player.rot_speed * dt);
    }
    if (keys[K_RIGHT]) {
        game->player.angle = wrap_angle(game->player.angle + game->player.rot_speed * dt);
    }

    float dx = cosf(game->player.angle);
    float dy = sinf(game->player.angle);
    float strafe_x = -dy;
    float strafe_y = dx;

    float move_x = 0.0f;
    float move_y = 0.0f;

    if (keys[K_W]) { move_x += dx; move_y += dy; }
    if (keys[K_S]) { move_x -= dx; move_y -= dy; }
    if (keys[K_A]) { move_x -= strafe_x; move_y -= strafe_y; }
    if (keys[K_D]) { move_x += strafe_x; move_y += strafe_y; }

    float len = sqrtf(move_x * move_x + move_y * move_y);
    if (len > 0.0001f) {
        move_x = (move_x / len) * (game->player.move_speed * dt);
        move_y = (move_y / len) * (game->player.move_speed * dt);
        game->player.bob_phase += dt * 11.0f;
    }

    float next_x = game->player.x + move_x;
    if (!is_solid(game, (int)next_x, (int)game->player.y)) {
        game->player.x = next_x;
    }

    float next_y = game->player.y + move_y;
    if (!is_solid(game, (int)game->player.x, (int)next_y)) {
        game->player.y = next_y;
    }

    if (interact_pressed) {
        toggle_door_in_front(game);
    }
    if (fire_pressed) {
        fire_weapon(game);
    }

    int enemies_alive = 0;
    for (int i = 0; i < game->sprite_count; i++) {
        Sprite *s = &game->sprites[i];
        if (!s->alive) continue;
        s->anim_timer += dt;

        float to_px = game->player.x - s->x;
        float to_py = game->player.y - s->y;
        float dist = sqrtf(to_px * to_px + to_py * to_py);

        if (s->kind == SPRITE_PICKUP) {
            if (dist < 0.65f) {
                s->alive = false;
                audio_play(SFX_PICKUP);
                game->player.ammo += 12;
                game->player.hp += 20;
                if (game->player.hp > 100) game->player.hp = 100;
            }
        } else if (s->kind == SPRITE_ENEMY) {
            enemies_alive++;
            bool can_see = has_line_of_sight(game, s->x, s->y, game->player.x, game->player.y);
            if (can_see && dist > 0.85f && dist < 6.0f) {
                float step_speed = 1.15f * dt;
                float sx = s->x + (to_px / dist) * step_speed;
                float sy = s->y + (to_py / dist) * step_speed;
                if (!is_solid(game, (int)sx, (int)s->y)) s->x = sx;
                if (!is_solid(game, (int)s->x, (int)sy)) s->y = sy;
            } else if (can_see && dist <= 0.85f && s->anim_timer >= 0.9f) {
                s->anim_timer = 0.0f;
                game->player.hp -= 12;
                game->player.damage_flash = 1.0f;
                audio_play(SFX_HIT);
                if (game->player.hp <= 0) {
                    game->player.hp = 0;
                    game->game_over = true;
                }
            }
        }
    }

    if (enemies_alive == 0 && !game->game_over) {
        game->victory = true;
    }
}

static uint8_t glyph_5x7(char c) {
    return 0;
}

static const uint8_t *get_glyph(char c) {
    static const uint8_t A[7] = {0x0E,0x11,0x11,0x1F,0x11,0x11,0x11};
    static const uint8_t C[7] = {0x0E,0x11,0x10,0x10,0x10,0x11,0x0E};
    static const uint8_t E[7] = {0x1F,0x10,0x10,0x1E,0x10,0x10,0x1F};
    static const uint8_t G[7] = {0x0E,0x11,0x10,0x17,0x11,0x11,0x0F};
    static const uint8_t I[7] = {0x1F,0x04,0x04,0x04,0x04,0x04,0x1F};
    static const uint8_t M[7] = {0x11,0x1B,0x15,0x15,0x11,0x11,0x11};
    static const uint8_t O[7] = {0x0E,0x11,0x11,0x11,0x11,0x11,0x0E};
    static const uint8_t P[7] = {0x1E,0x11,0x11,0x1E,0x10,0x10,0x10};
    static const uint8_t R[7] = {0x1E,0x11,0x11,0x1E,0x14,0x12,0x11};
    static const uint8_t S[7] = {0x0F,0x10,0x10,0x0E,0x01,0x01,0x1E};
    static const uint8_t T[7] = {0x1F,0x04,0x04,0x04,0x04,0x04,0x04};
    static const uint8_t V[7] = {0x11,0x11,0x11,0x11,0x11,0x0A,0x04};
    static const uint8_t Y[7] = {0x11,0x11,0x0A,0x04,0x04,0x04,0x04};
    static const uint8_t SP[7] = {0x00,0x00,0x00,0x00,0x00,0x00,0x00};

    (void)glyph_5x7;
    switch (c) {
        case 'A': return A;
        case 'C': return C;
        case 'E': return E;
        case 'G': return G;
        case 'I': return I;
        case 'M': return M;
        case 'O': return O;
        case 'P': return P;
        case 'R': return R;
        case 'S': return S;
        case 'T': return T;
        case 'V': return V;
        case 'Y': return Y;
        default:  return SP;
    }
}

static void draw_text(Game *game, int x, int y, const char *text, int scale, uint32_t color) {
    int len = (int)strlen(text);
    int char_w = 6 * scale;
    int start_x = x - (len * char_w) / 2;

    for (int i = 0; i < len; i++) {
        const uint8_t *g = get_glyph(text[i]);
        int cx = start_x + i * char_w;
        for (int row = 0; row < 7; row++) {
            for (int col = 0; col < 5; col++) {
                if (g[row] & (1u << (4 - col))) {
                    draw_rect(game, cx + col * scale, y + row * scale, scale, scale, color);
                }
            }
        }
    }
}


static void render_hud(Game *game) {
    if (game->victory || game->game_over) {
        for (int i = 0; i < SCREEN_W * SCREEN_H; i++) {
            game->framebuffer[i] = 0xFF000000;
        }
        if (game->victory) {
            draw_text(game, SCREEN_W / 2, SCREEN_H / 2 - 56, "VICTORY", 8, 0xFF22C55E);
        } else {
            draw_text(game, SCREEN_W / 2, SCREEN_H / 2 - 56, "GAME OVER", 8, 0xFFEF4444);
        }
        draw_text(game, SCREEN_W / 2, SCREEN_H / 2 + 24, "PRESS R TO RESTART", 3, 0xFFE5E7EB);
        return;
    }

    draw_rect(game, 16, 16, 184, 18, 0xFF111827);
    int hp_w = (game->player.hp * 180) / 100;
    uint32_t hp_col = (game->player.hp > 35) ? 0xFF22C55E : 0xFFEF4444;
    draw_rect(game, 18, 18, hp_w, 14, hp_col);

    draw_rect(game, 16, 40, 184, 14, 0xFF111827);
    int ammo_clamped = game->player.ammo > 40 ? 40 : game->player.ammo;
    int ammo_w = (ammo_clamped * 180) / 40;
    draw_rect(game, 18, 42, ammo_w, 10, 0xFFF59E0B);
}
static void render_raycast_3d(Game *game) {
    const int half_h = SCREEN_H / 2;

    for (int y = 0; y < SCREEN_H; y++) {
        float row_dist = 10.0f;
        if (y < half_h) {
            int dy_pix = half_h - y;
            if (dy_pix > 0) row_dist = (0.5f * (float)SCREEN_H) / (float)dy_pix;
            uint32_t ceil_col = shade_argb(0xFF283044, distance_light(row_dist));
            for (int x = 0; x < SCREEN_W; x++) {
                game->framebuffer[y * SCREEN_W + x] = ceil_col;
            }
        } else {
            int dy_pix = y - half_h;
            if (dy_pix > 0) row_dist = (0.5f * (float)SCREEN_H) / (float)dy_pix;
            uint32_t floor_col = shade_argb(0xFF3A3F4B, distance_light(row_dist));
            for (int x = 0; x < SCREEN_W; x++) {
                game->framebuffer[y * SCREEN_W + x] = floor_col;
            }
        }
    }

    float dir_x = cosf(game->player.angle);
    float dir_y = sinf(game->player.angle);
    float plane_k = 0.66f;
    float plane_x = -dir_y * plane_k;
    float plane_y = dir_x * plane_k;

    for (int x = 0; x < SCREEN_W; x++) {
        float camera_x = 2.0f * (float)x / (float)SCREEN_W - 1.0f;
        float ray_dir_x = dir_x + plane_x * camera_x;
        float ray_dir_y = dir_y + plane_y * camera_x;

        int map_x = (int)game->player.x;
        int map_y = (int)game->player.y;

        float delta_dist_x = (fabsf(ray_dir_x) < 1e-6f) ? 1e30f : fabsf(1.0f / ray_dir_x);
        float delta_dist_y = (fabsf(ray_dir_y) < 1e-6f) ? 1e30f : fabsf(1.0f / ray_dir_y);

        int step_x, step_y;
        float side_dist_x, side_dist_y;

        if (ray_dir_x < 0.0f) {
            step_x = -1;
            side_dist_x = (game->player.x - (float)map_x) * delta_dist_x;
        } else {
            step_x = 1;
            side_dist_x = ((float)map_x + 1.0f - game->player.x) * delta_dist_x;
        }

        if (ray_dir_y < 0.0f) {
            step_y = -1;
            side_dist_y = (game->player.y - (float)map_y) * delta_dist_y;
        } else {
            step_y = 1;
            side_dist_y = ((float)map_y + 1.0f - game->player.y) * delta_dist_y;
        }

        int hit = 0;
        int side = 0;

        while (hit == 0) {
            if (side_dist_x < side_dist_y) {
                side_dist_x += delta_dist_x;
                map_x += step_x;
                side = 0;
            } else {
                side_dist_y += delta_dist_y;
                map_y += step_y;
                side = 1;
            }

            if (map_x < 0 || map_x >= MAP_W || map_y < 0 || map_y >= MAP_H) {
                hit = 1;
            } else {
                int idx = map_y * MAP_W + map_x;
                int cell = game->map[idx];
                if (cell > 0 && !(cell == 3 && game->door_open[idx])) {
                    hit = cell;
                }
            }
        }

        float perp_wall_dist = (side == 0)
            ? (side_dist_x - delta_dist_x)
            : (side_dist_y - delta_dist_y);
        if (perp_wall_dist < 0.05f) {
            perp_wall_dist = 0.05f;
        }

        game->zbuffer[x] = perp_wall_dist;

        int line_height = (int)((float)SCREEN_H / perp_wall_dist);
        int draw_start = -line_height / 2 + half_h;
        int draw_end = line_height / 2 + half_h;
        if (draw_start < 0) draw_start = 0;
        if (draw_end >= SCREEN_H) draw_end = SCREEN_H - 1;

        float wall_x = (side == 0)
            ? (game->player.y + perp_wall_dist * ray_dir_y)
            : (game->player.x + perp_wall_dist * ray_dir_x);
        wall_x -= floorf(wall_x);

        int tex_x = (int)(wall_x * (float)TEX_SIZE);
        if (tex_x < 0) tex_x = 0;
        if (tex_x >= TEX_SIZE) tex_x = TEX_SIZE - 1;
        if ((side == 0 && ray_dir_x > 0.0f) || (side == 1 && ray_dir_y < 0.0f)) {
            tex_x = TEX_SIZE - tex_x - 1;
        }

        int tex_id = (hit - 1) % NUM_TEXTURES;
        float step = (float)TEX_SIZE / (float)line_height;
        float tex_pos = ((float)draw_start - (float)half_h + (float)line_height / 2.0f) * step;
        float side_factor = (side == 1) ? 0.78f : 1.0f;
        float shade = side_factor * distance_light(perp_wall_dist);

        for (int y = draw_start; y <= draw_end; y++) {
            int tex_y = (int)tex_pos;
            if (tex_y < 0) tex_y = 0;
            if (tex_y >= TEX_SIZE) tex_y = TEX_SIZE - 1;
            tex_pos += step;

            uint32_t color = shade_argb(game->textures[tex_id][tex_y * TEX_SIZE + tex_x], shade);
            put_pixel(game, x, y, color);
        }
    }

    int order[MAX_SPRITES];
    float dists[MAX_SPRITES];
    for (int i = 0; i < game->sprite_count; i++) {
        order[i] = i;
        float dx_s = game->player.x - game->sprites[i].x;
        float dy_s = game->player.y - game->sprites[i].y;
        dists[i] = dx_s * dx_s + dy_s * dy_s;
    }
    for (int i = 0; i < game->sprite_count; i++) {
        for (int j = i + 1; j < game->sprite_count; j++) {
            if (dists[i] < dists[j]) {
                float td = dists[i]; dists[i] = dists[j]; dists[j] = td;
                int ti = order[i]; order[i] = order[j]; order[j] = ti;
            }
        }
    }

    float inv_det = 1.0f / (plane_x * dir_y - dir_x * plane_y);

    for (int idx = 0; idx < game->sprite_count; idx++) {
        const Sprite *s = &game->sprites[order[idx]];
        if (!s->alive) continue;

        float sx = s->x - game->player.x;
        float sy = s->y - game->player.y;

        float tx = inv_det * (dir_y * sx - dir_x * sy);
        float ty = inv_det * (-plane_y * sx + plane_x * sy);
        if (ty <= 0.1f) continue;

        int screen_x = (int)(((float)SCREEN_W / 2.0f) * (1.0f + tx / ty));
        int sprite_h = (int)fabsf((float)SCREEN_H / ty);
        int sprite_w = sprite_h;

        int draw_start_y = -sprite_h / 2 + half_h;
        int draw_end_y = sprite_h / 2 + half_h;
        if (draw_start_y < 0) draw_start_y = 0;
        if (draw_end_y >= SCREEN_H) draw_end_y = SCREEN_H - 1;

        int draw_start_x = -sprite_w / 2 + screen_x;
        int draw_end_x = sprite_w / 2 + screen_x;
        if (draw_start_x < 0) draw_start_x = 0;
        if (draw_end_x >= SCREEN_W) draw_end_x = SCREEN_W - 1;

        float light = distance_light(ty);
        uint32_t base_col = (s->kind == SPRITE_ENEMY) ? 0xFFEF4444 : 0xFF22C55E;
        uint32_t col = shade_argb(base_col, light);

        for (int stripe = draw_start_x; stripe <= draw_end_x; stripe++) {
            if (ty < game->zbuffer[stripe]) {
                int rel_x = stripe - (screen_x - sprite_w / 2);
                bool border_x = (rel_x < sprite_w / 8 || rel_x > sprite_w - sprite_w / 8);
                for (int y = draw_start_y; y <= draw_end_y; y++) {
                    int rel_y = y - (half_h - sprite_h / 2);
                    bool border_y = (rel_y < sprite_h / 8 || rel_y > sprite_h - sprite_h / 8);
                    uint32_t pix = (border_x || border_y) ? shade_argb(0xFFFACC15, light) : col;
                    put_pixel(game, stripe, y, pix);
                }
            }
        }
    }

    for (int d = -6; d <= 6; d++) {
        put_pixel(game, SCREEN_W / 2 + d, half_h, 0xFFE5E7EB);
        put_pixel(game, SCREEN_W / 2, half_h + d, 0xFFE5E7EB);
    }

    int bob_x = (int)(cosf(game->player.bob_phase * 0.5f) * 10.0f);
    int bob_y = (int)(fabsf(sinf(game->player.bob_phase)) * 8.0f);
    int recoil_y = (int)(game->player.recoil * 22.0f);

    int gun_w = 90;
    int gun_h = 130;
    int gun_x = SCREEN_W / 2 - gun_w / 2 + bob_x;
    int gun_y = SCREEN_H - gun_h + bob_y + recoil_y;

    draw_rect(game, gun_x + 28, gun_y, 34, gun_h, 0xFF4B5563);
    draw_rect(game, gun_x + 10, gun_y + 55, 70, 75, 0xFF1F2937);
    if (game->player.recoil > 0.55f) {
        draw_rect(game, gun_x + 22, gun_y - 24, 46, 24, 0xFFFACC15);
    }

    if (game->player.damage_flash > 0.05f) {
        draw_rect(game, 0, 0, SCREEN_W, 10, 0xFFEF4444);
        draw_rect(game, 0, SCREEN_H - 10, SCREEN_W, 10, 0xFFEF4444);
        draw_rect(game, 0, 0, 10, SCREEN_H, 0xFFEF4444);
        draw_rect(game, SCREEN_W - 10, 0, 10, SCREEN_H, 0xFFEF4444);
    }

    render_hud(game);
}

static void render_debug_2d(Game *game) {
    const int tile = 44;
    const int ox = 40;
    const int oy = 40;

    for (int y = 0; y < SCREEN_W * SCREEN_H; y++) {
        game->framebuffer[y] = 0xFF14161A;
    }

    for (int gy = 0; gy < MAP_H; gy++) {
        for (int gx = 0; gx < MAP_W; gx++) {
            int idx = gy * MAP_W + gx;
            int cell = game->map[idx];
            uint32_t color = 0xFF23272F;
            if (cell == 1) color = 0xFF5A6577;
            else if (cell == 2) color = 0xFF9B4444;
            else if (cell == 3) color = game->door_open[idx] ? 0xFF2E3A46 : 0xFFEAB308;
            draw_rect(game, ox + gx * tile, oy + gy * tile, tile - 2, tile - 2, color);
        }
    }

    for (int i = 0; i < game->sprite_count; i++) {
        const Sprite *s = &game->sprites[i];
        if (!s->alive) continue;
        int sx = ox + (int)(s->x * tile);
        int sy = oy + (int)(s->y * tile);
        uint32_t sc = (s->kind == SPRITE_ENEMY) ? 0xFFEF4444 : 0xFF22C55E;
        draw_rect(game, sx - 4, sy - 4, 8, 8, sc);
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

void game_render(Game *game) {
    if (game->view_3d) {
        render_raycast_3d(game);
    } else {
        render_debug_2d(game);
    }
}