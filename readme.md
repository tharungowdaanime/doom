# Doom
This is a Doom-style game with boxes as enemies, written to learn raycasting 3D game development in C.

# What It Does

The engine takes a 12x12 grid map (`map1.txt`) and renders a first-person 3D view on a CPU framebuffer.
In this you can move around rooms, open yellow-striped security doors by pressing `E`, pick up ammo/health items, shoot enemies (red boxes), and press `R` to restart.

# How It Does It

From the player's `(px, py)` and camera `(plane_x, plane_y)` positions, we shoot a ray out for each vertical column `x` on the screen. We then move along the grid using DDA to progress toward a wall (`1`, `2`) or a sealed door (`3` where `door_open` is false).

For each column, `ray_dir_x` and `ray_dir_y` are calculated as `dir_x + plane_x * camera_x` and `dir_y + plane_y * camera_x`, where `camera_x` varies from `-1` to `+1`. Both `side_dist_x` and `side_dist_y` (distances to the next vertical and horizontal grid lines) and `delta_dist_x` and `delta_dist_y` (grid line spacing) are maintained. Movement is made along the closest side (`side_dist`) until a wall/door is found.

Rather than using the actual rays' length to avoid a fisheye effect, we calculate the distance to the wall (`perp_wall_dist`) and store it in `game->zbuffer[x]`. The height of the wall section displayed (`line_height`) is then determined as `SCREEN_H / perp_wall_dist`. `wall_x` is converted to refer to a 64x64 pixel procedural texture. Side light shading (`0.78` factor for one axis) and falloff based on distance are also applied. Depth-ordered sprites are then only drawn where `ty < game->zbuffer[stripe]`.

For both gameplay and AI, `has_line_of_sight` determines whether a line of sight exists between two points. This prevents enemies from following and attacking through walls, and ensures bullets also obey lines of sight (and cannot pass through them). Sound effects (for shooting, hitting, collecting, and opening doors) are generated synthetically (rather than reading from pre-recorded `.wav` files). Small 5x7 pixel bitmaps are used to render end-of-game displays.

# Project Structure
- `src/main.c` - SDL3 window/renderer setup, streaming `ARGB8888` texture upload, keyboard/mouse input (including relative mouse look and `M` toggle), `R` restart, `Tab` 2D debug toggle, and window title HUD.
- `src/game.c` - Core game state, map loader with fallback map, `is_solid`, `has_line_of_sight`, DDA raycaster, Z-buffered sprite renderer, weapon viewmodel, procedural textures, HUD, and 5x7 victory/game-over screen. `src/game.h` is its header file.
- `src/audio.c` - Procedural SDL3 sound effect synthesis and playback. `src/audio.h` is its header file.
- `levels/map1.txt` - 12x12 level grid (`1`/`2` walls, `3` doors, `@` player spawn, `E` enemies, `P` pickups).
- `Makefile` - Build targets for compiling with `gcc -std=c17`, SDL3, and `-lm`.

# Controls
- Use `W` to move forward, `S` to move backward, `A` to move left, and `D` to move right.
- Use the mouse or Left/Right keys to turn (`M` toggles relative mouse look).
- Use left click on the mouse or `Space` to shoot.
- Use `E` to close or open the door in front of you.
- Use `Tab` to open up the 2D map view.
- Use `R` to restart the game.
- Use `Esc` to quit the game.

# Build
Use this to build from the code:
```bash
gcc -std=c17 -Wall -Wextra -Isrc src/main.c src/game.c src/audio.c -o main -lSDL3 -lm
./main
```


# Things To Add/Improve

-  Prevent alive enemies from overlapping/stacking onto the same coordinates during movement.
- Add multiple levels(map2.txt,map3.txt) and a level-complete transition.
- Add animated sliding doors.
- Add a enemy sprite texture instead of coloured boxes.
