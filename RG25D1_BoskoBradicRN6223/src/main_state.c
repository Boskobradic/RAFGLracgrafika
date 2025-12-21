#include <main_state.h>
#include <math.h>
#include <rafgl.h>

static rafgl_raster_t raster;
static rafgl_texture_t tex;
static rafgl_raster_t map_color;
static rafgl_raster_t map_color_true;
static rafgl_raster_t map_path;
static rafgl_spritesheet_t player_sheet;
static rafgl_raster_t enemy_sprite;
static int has_player = 0;
static int has_enemy = 0;
static int player_visible = 1;
static int night_mode = 0;

static float shake_intensity = 0.0f;
static float shake_duration = 0.0f;
static int shake_offset_x = 0;
static int shake_offset_y = 0;

static int player_hit = 0;
static float player_hit_time = 0.0f;

typedef struct {
    float x, y;
    float speed;
    float size;
    float target_size;
    float scale_speed;
} Enemy;

static Enemy enemy;

typedef struct {
    float x, y;
    float vx, vy;
    float lifetime;
    float initial_lifetime;
    int active;
    rafgl_pixel_rgb_t color;
} Particle;

#define MAX_PARTICLES 100
static Particle particles[MAX_PARTICLES];

typedef struct {
    float x, y;
    float speed;
    int current_frame;
    float anim_time;
    int direction;
} Player;

static Player player;

void main_state_init(GLFWwindow *window, void *args, int width, int height)
{
    printf("Initializing main state...\n");

    rafgl_raster_init(&raster, 715, 473);
    printf("Raster initialized: %dx%d\n", 715, 473);

    int result = rafgl_raster_load_from_image(&map_color, "../RG25D1_BoskoBradicRN6223/res/mapa.png");
    if (result != 0 || map_color.data == NULL) {
        printf("WARNING: Could not load map_color.png, creating default...\n");
        rafgl_raster_init(&map_color, 715, 473);
        for(int y = 0; y < map_color.height; y++) {
            for(int x = 0; x < map_color.width; x++) {
                pixel_at_m(map_color, x, y).rgba = rafgl_RGB(50, 150, 50);
            }
        }
    } else {
        printf("Map color loaded: %dx%d\n", map_color.width, map_color.height);
        rafgl_raster_copy(&map_color_true, &map_color);
    }

    result = rafgl_raster_load_from_image(&map_path, "../RG25D1_BoskoBradicRN6223/res/mapacb1.png");
    if (result != 0 || map_path.data == NULL) {
        printf("WARNING: Could not load map_path.png, creating default...\n");
        rafgl_raster_init(&map_path, 715, 473);
        for(int y = 0; y < map_path.height; y++) {
            for(int x = 0; x < map_path.width; x++) {
                pixel_at_m(map_path, x, y).rgba = rafgl_RGB(255, 255, 255);
            }
        }
    } else {
        printf("Map path loaded: %dx%d\n", map_path.width, map_path.height);
    }

    has_player = 0;
    rafgl_spritesheet_init(&player_sheet, "../RG25D1_BoskoBradicRN6223/res/player.png", 8, 4);
    if (player_sheet.sheet.data != NULL) {
        has_player = 1;
        printf("Player sprite loaded: %dx%d, frame: %dx%d\n",
               player_sheet.sheet.width, player_sheet.sheet.height,
               player_sheet.frame_width, player_sheet.frame_height);
    } else {
        printf("WARNING: Could not load player.png\n");
    }

    player.x = 100.0f;
    player.y = 100.0f;
    player.speed = 100.0f;
    player.current_frame = 0;
    player.anim_time = 0.0f;
    player.direction = 0;

    has_enemy = 0;
    result = rafgl_raster_load_from_image(&enemy_sprite, "../RG25D1_BoskoBradicRN6223/res/garlic.png");
    if (result != 0 || enemy_sprite.data == NULL) {
        printf("WARNING: Could not load garlic.png\n");
    } else {
        has_enemy = 1;
        printf("Enemy sprite loaded: %dx%d\n", enemy_sprite.width, enemy_sprite.height);
    }

    enemy.x = 400.0f;
    enemy.y = 300.0f;
    enemy.speed = 50.0f;
    enemy.size = 32.0f;
    enemy.target_size = 32.0f;
    enemy.scale_speed = 30.0f;

    for(int i = 0; i < MAX_PARTICLES; i++) {
        particles[i].active = 0;
    }

    rafgl_texture_init(&tex);

    glClearColor(0.0f, 0.0f, 0.0f, 1.0f);

    printf("Initialization complete!\n");
}

int is_walkable(int x, int y)
{
    if (map_path.data == NULL) return 1;

    if (x < 0 || x >= map_path.width || y < 0 || y >= map_path.height)
        return 0;

    rafgl_pixel_rgb_t pixel = pixel_at_m(map_path, x, y);

    return (pixel.r > 200 && pixel.g > 200 && pixel.b > 200);
}

int is_on_yellow(int x, int y)
{
    if (map_path.data == NULL) return 0;

    if (x < 0 || x >= map_path.width || y < 0 || y >= map_path.height)
        return 0;

    rafgl_pixel_rgb_t pixel = pixel_at_m(map_path, x, y);

    return (pixel.r > 200 && pixel.g > 200 && pixel.b < 100);
}

void draw_sprite_with_transparency(rafgl_raster_t *raster, rafgl_spritesheet_t *spritesheet,
                                   int sheet_x, int sheet_y, int x, int y)
{
    int fl, fr, fu, fd;
    int flc, frc, fuc, fdc;
    int xi, yi;

    rafgl_pixel_rgb_t sampled;

    fl = x;
    fr = x + spritesheet->frame_width;
    fu = y;
    fd = y + spritesheet->frame_height;

    flc = rafgl_max_m(fl, 0);
    frc = rafgl_min_m(fr, raster->width);
    fuc = rafgl_max_m(fu, 0);
    fdc = rafgl_min_m(fd, raster->height);

    for(yi = fuc; yi < fdc; yi++)
    {
        for(xi = flc; xi < frc; xi++)
        {
            sampled = pixel_at_m(spritesheet->sheet,
                                 sheet_x * spritesheet->frame_width + xi - fl,
                                 sheet_y * spritesheet->frame_height + yi - fu);

            if ((sampled.r > 10 || sampled.g > 10 || sampled.b > 10) && sampled.a > 10)
            {
                pixel_at_pm(raster, xi, yi) = sampled;
            }
        }
    }
}

void draw_vignette(rafgl_raster_t *raster, int center_x, int center_y, int is_night)
{
    int x, y, radius;
    float distance, intensity, alpha;
    rafgl_pixel_rgb_t pixel, original;
    radius = is_night ? 50 : 30;

    int min_x = rafgl_max_m(0, center_x - radius);
    int max_x = rafgl_min_m(raster->width - 1, center_x + radius);
    int min_y = rafgl_max_m(0, center_y - radius);
    int max_y = rafgl_min_m(raster->height - 1, center_y + radius);

    for(y = min_y; y <= max_y; y++)
    {
        for(x = min_x; x <= max_x; x++)
        {
            distance = sqrtf((x - center_x) * (x - center_x) + (y - center_y) * (y - center_y));

            if(distance < radius)
            {
                float normalized_dist = distance / radius;

                original = pixel_at_m(map_color, x, y);
                pixel = original;

                if(is_night)
                {
                    alpha = (1.0f - normalized_dist) * 0.85f;
                    intensity = 1.0f + alpha * 0.8f;
                    pixel.r = rafgl_saturatei(original.r * intensity);
                    pixel.g = rafgl_saturatei(original.g * intensity);
                    pixel.b = rafgl_saturatei(original.b * intensity);
                }
                else
                {
                    alpha = (1.0f - normalized_dist) * 0.45f;
                    intensity = 1.0f - alpha * 0.7f;
                    pixel.r = rafgl_saturatei(original.r * intensity);
                    pixel.g = rafgl_saturatei(original.g * intensity);
                    pixel.b = rafgl_saturatei(original.b * intensity);
                }

                pixel_at_pm(raster, x, y) = pixel;
            }
        }
    }
}

void apply_night_filter(rafgl_raster_t *raster)
{
    int x, y;
    rafgl_pixel_rgb_t pixel;

    for(y = 0; y < raster->height; y++)
    {
        for(x = 0; x < raster->width; x++)
        {
            pixel = pixel_at_pm(raster, x, y);

            pixel.r = pixel.r * 0.3f;
            pixel.g = pixel.g * 0.3f;
            pixel.b = pixel.b * 0.5f;

            pixel_at_pm(raster, x, y) = pixel;
        }
    }
}

void disable_night_filter(rafgl_raster_t *raster)
{
    rafgl_raster_copy(raster, &map_color_true);
}

void spawn_particle(float x, float y, int direction)
{
    for(int i = 0; i < MAX_PARTICLES; i++) {
        if (!particles[i].active) {
            particles[i].x = x;
            particles[i].y = y;
            particles[i].lifetime = 1.0f;
            particles[i].initial_lifetime = 1.0f;
            particles[i].active = 1;

            float speed = 300.0f;
            switch(direction) {
                case 0:
                    particles[i].vx = 0;
                    particles[i].vy = speed;
                    break;
                case 1:
                    particles[i].vx = 0;
                    particles[i].vy = -speed;
                    break;
                case 2:
                    particles[i].vx = -speed;
                    particles[i].vy = 0;
                    break;
                case 3:
                    particles[i].vx = speed;
                    particles[i].vy = 0;
                    break;
            }

            particles[i].color.r = 255;
            particles[i].color.g = 150 + rand() % 100;
            particles[i].color.b = 0;
            particles[i].color.a = 255;

            break;
        }
    }
}

void update_particles(float delta_time)
{
    for(int i = 0; i < MAX_PARTICLES; i++) {
        if (particles[i].active) {
            if ( particles[i].x + particles[i].vx * delta_time <= 8 ||
                particles[i].x + particles[i].vx * delta_time >= 705 ||
                particles[i].y + particles[i].vy * delta_time <= 8 ||
                particles[i].y + particles[i].vy * delta_time >=  465) {
                particles[i].active = 0;
                continue;
            }

            particles[i].x += particles[i].vx * delta_time;
            particles[i].y += particles[i].vy * delta_time;

            particles[i].lifetime -= delta_time;

            if (particles[i].lifetime <= 0) {
                particles[i].active = 0;
            }
        }
    }
}

void draw_particles(rafgl_raster_t *raster)
{
    for(int i = 0; i < MAX_PARTICLES; i++) {
        if (particles[i].active) {
            int x = (int)particles[i].x;
            int y = (int)particles[i].y;

            float fade = particles[i].lifetime / particles[i].initial_lifetime;

            int size = 3 + (int)(fade * 4);

            rafgl_pixel_rgb_t color = particles[i].color;
            color.r *= fade;
            color.g *= fade;
            color.b *= fade;

            rafgl_raster_draw_circle(raster, x, y, size, color.rgba);

            if (size > 2) {
                rafgl_pixel_rgb_t center_color;
                center_color.r = rafgl_min_m(255, color.r * 1.5f);
                center_color.g = rafgl_min_m(255, color.g * 1.5f);
                center_color.b = rafgl_min_m(255, color.b * 1.5f);
                center_color.a = 255;
                rafgl_raster_draw_circle(raster, x, y, size / 2, center_color.rgba);
            }
        }
    }
}

void draw_scaled_sprite(rafgl_raster_t *raster, rafgl_raster_t *sprite, int x, int y, float scale)
{
    if (sprite->data == NULL) return;

    int new_width = (int)(sprite->width * scale);
    int new_height = (int)(sprite->height * scale);

    int min_x = rafgl_max_m(0, x);
    int max_x = rafgl_min_m(raster->width, x + new_width);
    int min_y = rafgl_max_m(0, y);
    int max_y = rafgl_min_m(raster->height, y + new_height);

    for(int yi = min_y; yi < max_y; yi++) {
        for(int xi = min_x; xi < max_x; xi++) {
            float u = (float)(xi - x) / new_width;
            float v = (float)(yi - y) / new_height;

            rafgl_pixel_rgb_t sampled = rafgl_bilinear_sample(sprite, u, v);

            if (sampled.r < 250 || sampled.g < 250 || sampled.b < 250) {
                pixel_at_pm(raster, xi, yi) = sampled;
            }
        }
    }
}

void update_screen_shake(float delta_time)
{
    if (shake_duration > 0) {
        shake_duration -= delta_time;

        shake_offset_x = (rand() % (int)(shake_intensity * 2)) - shake_intensity;
        shake_offset_y = (rand() % (int)(shake_intensity * 2)) - shake_intensity;

        if (shake_duration <= 0) {
            shake_offset_x = 0;
            shake_offset_y = 0;
        }
    }
}

void update_enemy(float delta_time)
{
    if (!has_enemy) return;

    float dx = player.x - enemy.x;
    float dy = player.y - enemy.y;
    float distance = sqrtf(dx * dx + dy * dy);

    float collision_distance = (enemy.size + (has_player ? player_sheet.frame_width : 32)) / 2;
    if (distance < collision_distance) {
        shake_intensity = 10.0f;
        shake_duration = 0.3f;
        player_hit = 1;
        player_hit_time = 0.3f;

        printf("Player hit by enemy! Screen shake activated.\n");

        enemy.x -= dx * 0.5f;
        enemy.y -= dy * 0.5f;
        return;
    }

    if (distance < 150.0f) {
        enemy.target_size = 64.0f;
    } else {
        enemy.target_size = 32.0f;
    }

    if (enemy.size < enemy.target_size) {
        enemy.size += enemy.scale_speed * delta_time;
        if (enemy.size > enemy.target_size) enemy.size = enemy.target_size;
    } else if (enemy.size > enemy.target_size) {
        enemy.size -= enemy.scale_speed * delta_time;
        if (enemy.size < enemy.target_size) enemy.size = enemy.target_size;
    }

    if (distance > 1.0f) {
        dx /= distance;
        dy /= distance;

        enemy.x += dx * enemy.speed * delta_time;
        enemy.y += dy * enemy.speed * delta_time;
    }
}

void main_state_update(GLFWwindow *window, float delta_time, rafgl_game_data_t *game_data, void *args)
{
    float new_x = player.x;
    float new_y = player.y;
    int moving = 0;

    if (player_hit) {
        player_hit_time -= delta_time;
        if (player_hit_time <= 0) {
            player_hit = 0;
        }
    }

    if (game_data->keys_pressed[RAFGL_KEY_N])
    {
        night_mode = !night_mode;
        if (night_mode)
        {
            apply_night_filter(&map_color);
        }
        else
        {
            disable_night_filter(&map_color);
        }
        printf("Night mode: %s\n", night_mode ? "ON" : "OFF");
    }

    if (game_data->keys_pressed[RAFGL_KEY_SPACE])
    {
        float spawn_x = player.x + (has_player ? player_sheet.frame_width / 2 : 16);
        float spawn_y = player.y + (has_player ? player_sheet.frame_height / 2 : 16);
        spawn_particle(spawn_x, spawn_y, player.direction);
    }

    update_particles(delta_time);

    update_enemy(delta_time);

    update_screen_shake(delta_time);

    if (game_data->keys_down[RAFGL_KEY_W] || game_data->keys_down[RAFGL_KEY_UP])
    {
        new_y -= player.speed * delta_time;
        player.direction = 1;
        moving = 1;
    }
    if (game_data->keys_down[RAFGL_KEY_S] || game_data->keys_down[RAFGL_KEY_DOWN])
    {
        new_y += player.speed * delta_time;
        player.direction = 0;
        moving = 1;
    }
    if (game_data->keys_down[RAFGL_KEY_A] || game_data->keys_down[RAFGL_KEY_LEFT])
    {
        new_x -= player.speed * delta_time;
        player.direction = 2;
        moving = 1;
    }
    if (game_data->keys_down[RAFGL_KEY_D] || game_data->keys_down[RAFGL_KEY_RIGHT])
    {
        new_x += player.speed * delta_time;
        player.direction = 3;
        moving = 1;
    }

    if (has_player) {
        int player_center_x = (int)(new_x + player_sheet.frame_width / 2);
        int player_center_y = (int)(new_y + player_sheet.frame_height / 2);

        if (is_walkable(player_center_x, player_center_y) || is_on_yellow(player_center_x, player_center_y))
        {
            player.x = new_x;
            player.y = new_y;
        }

        player_visible = !is_on_yellow(player_center_x, player_center_y);

    } else {
        player.x = new_x;
        player.y = new_y;
    }

    if (moving)
    {
        player.anim_time += delta_time;
        if (player.anim_time > 0.1f)
        {
            player.current_frame = (player.current_frame + 1) % 8;
            player.anim_time = 0.0f;
        }
    }
    else
    {
        player.current_frame = 0;
        player.anim_time = 0.0f;
    }

    if (has_player) {
        player.x = rafgl_clampf(player.x, 0, map_color.width - player_sheet.frame_width);
        player.y = rafgl_clampf(player.y, 0, map_color.height - player_sheet.frame_height);
    } else {
        player.x = rafgl_clampf(player.x, 0, map_color.width - 32);
        player.y = rafgl_clampf(player.y, 0, map_color.height - 32);
    }
}

void main_state_render(GLFWwindow *window, void *args)
{
    if (map_color.data != NULL) {
        rafgl_raster_copy(&raster, &map_color);
    }

    if (player_visible) {
        int vignette_center_x = (int)(player.x + (has_player ? player_sheet.frame_width / 2 : 16));
        int vignette_center_y = (int)(player.y + (has_player ? player_sheet.frame_height / 2 : 16));

        draw_vignette(&raster, vignette_center_x, vignette_center_y, night_mode);
    }

    draw_particles(&raster);

    if (has_enemy) {
        float scale = enemy.size / enemy_sprite.width;
        int enemy_draw_x = (int)(enemy.x - enemy.size / 2);
        int enemy_draw_y = (int)(enemy.y - enemy.size / 2);
        draw_scaled_sprite(&raster, &enemy_sprite, enemy_draw_x, enemy_draw_y, scale);
    }

    if (player_visible) {
        if (has_player && player_sheet.sheet.data != NULL) {
            int sprite_x = player.current_frame;
            int sprite_y = player.direction;

            if (player_hit) {
                rafgl_raster_t red_player;
                rafgl_raster_init(&red_player, player_sheet.frame_width, player_sheet.frame_height);

                for(int y = 0; y < player_sheet.frame_height; y++) {
                    for(int x = 0; x < player_sheet.frame_width; x++) {
                        rafgl_pixel_rgb_t orig = pixel_at_m(player_sheet.sheet,
                            sprite_x * player_sheet.frame_width + x,
                            sprite_y * player_sheet.frame_height + y);
                        rafgl_pixel_rgb_t red;
                        red.r = rafgl_min_m(255, orig.r + 100);
                        red.g = rafgl_max_m(0, orig.g - 50);
                        red.b = rafgl_max_m(0, orig.b - 50);
                        red.a = orig.a;
                        pixel_at_m(red_player, x, y) = red;
                    }
                }

                for(int yi = 0; yi < red_player.height; yi++) {
                    for(int xi = 0; xi < red_player.width; xi++) {
                        rafgl_pixel_rgb_t px = pixel_at_m(red_player, xi, yi);
                        if ((px.r > 10 || px.g > 10 || px.b > 10) && px.a > 10) {
                            int draw_x = (int)player.x + xi + shake_offset_x;
                            int draw_y = (int)player.y + yi + shake_offset_y;
                            if (draw_x >= 0 && draw_x < raster.width && draw_y >= 0 && draw_y < raster.height) {
                                pixel_at_m(raster, draw_x, draw_y) = px;
                            }
                        }
                    }
                }

                rafgl_raster_cleanup(&red_player);
            } else {
                draw_sprite_with_transparency(&raster, &player_sheet,
                                             sprite_x, sprite_y,
                                             (int)player.x + shake_offset_x,
                                             (int)player.y + shake_offset_y);
            }
        } else {
            rafgl_raster_draw_rectangle(&raster,
                                        (int)player.x + shake_offset_x,
                                        (int)player.y + shake_offset_y,
                                        32, 32, rafgl_RGB(255, 0, 0));
        }
    }

    char info_text[128];
    sprintf(info_text, "WASD - Move | SPACE - Shoot | N - Night | Pos: %.0f, %.0f | %s | %s",
            player.x, player.y,
            player_visible ? "VISIBLE" : "HIDDEN",
            night_mode ? "NIGHT" : "DAY");
    rafgl_raster_draw_string(&raster, info_text, 10, 10,
                            rafgl_RGB(255, 255, 255), RAFGL_FONT_SMALL);

    if (!has_player) {
        rafgl_raster_draw_string(&raster, "Player sprite missing - using red square",
                                10, 30, rafgl_RGB(255, 255, 0), RAFGL_FONT_SMALL);
    }

    rafgl_raster_draw_string(&raster, "Yellow = Hidden | White = Visible",
                            10, 50, rafgl_RGB(200, 200, 200), RAFGL_FONT_SMALL);

    rafgl_texture_load_from_raster(&tex, &raster);
    rafgl_texture_show(&tex, 0);
}

void main_state_cleanup(GLFWwindow *window, void *args)
{
    rafgl_raster_cleanup(&raster);

    if (map_color.data != NULL)
        rafgl_raster_cleanup(&map_color);

    if (map_color_true.data != NULL)
        rafgl_raster_cleanup(&map_color_true);

    if (map_path.data != NULL)
        rafgl_raster_cleanup(&map_path);

    if (has_player && player_sheet.sheet.data != NULL)
        rafgl_raster_cleanup(&player_sheet.sheet);

    if (has_enemy && enemy_sprite.data != NULL)
        rafgl_raster_cleanup(&enemy_sprite);

    rafgl_texture_cleanup(&tex);

    printf("Cleanup complete!\n");
}