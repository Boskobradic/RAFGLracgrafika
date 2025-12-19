#include <main_state.h>
#include <math.h>
#include <rafgl.h>

static rafgl_raster_t raster;
static rafgl_texture_t tex;
static rafgl_raster_t map_color;
static rafgl_raster_t map_color_true;// Mapa u boji
static rafgl_raster_t map_path;       // Crno-bela mapa putanje
static rafgl_spritesheet_t player_sheet;
static rafgl_raster_t enemy_sprite;   // Neprijatelj sprite
static int has_player = 0;            // Da li je sprite učitan
static int has_enemy = 0;             // Da li je enemy sprite učitan
static int player_visible = 1;        // Da li je igrač vidljiv
static int night_mode = 0;            // Da li je noćni režim aktivan

// Screen shake
static float shake_intensity = 0.0f;
static float shake_duration = 0.0f;
static int shake_offset_x = 0;
static int shake_offset_y = 0;

// Powerup struktura
typedef struct {
    float x, y;
    int active;
    float anim_time;  // Za animaciju
} Powerup;

static Powerup powerup;

// Enemy struktura
typedef struct {
    float x, y;           // Pozicija
    float speed;          // Brzina kretanja
    float size;           // Trenutna veličina (32-64)
    float target_size;    // Ciljna veličina
    float scale_speed;    // Brzina skaliranja
    int hit;              // Da li je pogođen
    float hit_time;       // Vreme od pogotka
    int health;           // Životi
} Enemy;

static Enemy enemy;

// Particle struktura
typedef struct {
    float x, y;           // Pozicija
    float vx, vy;         // Brzina (velocity)
    float lifetime;       // Preostalo vreme života
    float initial_lifetime; // Početno vreme života
    int active;           // Da li je particle aktivna
    rafgl_pixel_rgb_t color; // Boja particle
} Particle;

#define MAX_PARTICLES 100
static Particle particles[MAX_PARTICLES];

// Pozicija i stanje igrača
typedef struct {
    float x, y;           // Pozicija
    float speed;          // Brzina kretanja
    int current_frame;    // Trenutni frejm animacije
    float anim_time;      // Vreme za animaciju
    int direction;        // Pravac kretanja
    int powered_up;       // Da li ima powerup
    float scale;          // Veličina igrača
} Player;

static Player player;

void main_state_init(GLFWwindow *window, void *args, int width, int height)
{
    printf("Initializing main state...\n");

    // Inicijalizacija rastera za prikaz
    rafgl_raster_init(&raster, 715, 473);
    printf("Raster initialized: %dx%d\n", 715, 473);

    // Pokušaj učitavanja mape u boji
    int result = rafgl_raster_load_from_image(&map_color, "../RAFGL/res/mapa.png");
    if (result != 0 || map_color.data == NULL) {
        printf("WARNING: Could not load map_color.png, creating default...\n");
        rafgl_raster_init(&map_color, 715, 473);
        // Popuni zelenom bojom kao test
        for(int y = 0; y < map_color.height; y++) {
            for(int x = 0; x < map_color.width; x++) {
                pixel_at_m(map_color, x, y).rgba = rafgl_RGB(50, 150, 50);
            }
        }
    } else {
        printf("Map color loaded: %dx%d\n", map_color.width, map_color.height);
        rafgl_raster_copy(&map_color_true, &map_color);
    }

    // Pokušaj učitavanja crno-bele mape putanje
    result = rafgl_raster_load_from_image(&map_path, "../RAFGL/res/mapacb1.png");
    if (result != 0 || map_path.data == NULL) {
        printf("WARNING: Could not load map_path.png, creating default...\n");
        rafgl_raster_init(&map_path, 715, 473);
        // Popuni belom bojom (sve prohodmo)
        for(int y = 0; y < map_path.height; y++) {
            for(int x = 0; x < map_path.width; x++) {
                pixel_at_m(map_path, x, y).rgba = rafgl_RGB(255, 255, 255);
            }
        }
    } else {
        printf("Map path loaded: %dx%d\n", map_path.width, map_path.height);
    }

    // Pokušaj učitavanja sprite sheet-a igrača (8x4 = 8 kolona, 4 reda)
    has_player = 0;
    rafgl_spritesheet_init(&player_sheet, "../RAFGL/res/player.png", 8, 4);
    if (player_sheet.sheet.data != NULL) {
        has_player = 1;
        printf("Player sprite loaded: %dx%d, frame: %dx%d\n",
               player_sheet.sheet.width, player_sheet.sheet.height,
               player_sheet.frame_width, player_sheet.frame_height);
    } else {
        printf("WARNING: Could not load player.png\n");
    }

    // Inicijalizacija igrača
    player.x = 100.0f;
    player.y = 100.0f;
    player.speed = 100.0f;  // piksela po sekundi
    player.current_frame = 0;
    player.anim_time = 0.0f;
    player.direction = 0;
    player.powered_up = 0;
    player.scale = 1.0f;

    // Pokušaj učitavanja enemy sprite-a
    has_enemy = 0;
    result = rafgl_raster_load_from_image(&enemy_sprite, "../RAFGL/res/garlic.png");
    if (result != 0 || enemy_sprite.data == NULL) {
        printf("WARNING: Could not load garlic.png\n");
    } else {
        has_enemy = 1;
        printf("Enemy sprite loaded: %dx%d\n", enemy_sprite.width, enemy_sprite.height);
    }

    // Inicijalizacija neprijatelja
    enemy.x = 400.0f;
    enemy.y = 300.0f;
    enemy.speed = 50.0f;  // Sporiji od igrača
    enemy.size = 32.0f;   // Početna veličina
    enemy.target_size = 32.0f;
    enemy.scale_speed = 30.0f; // Brzina skaliranja piksela/s
    enemy.hit = 0;
    enemy.hit_time = 0.0f;
    enemy.health = 3;     // 3 pogotka za ubistvo

    // Inicijalizacija powerup-a
    powerup.active = 0;
    powerup.x = 0;
    powerup.y = 0;
    powerup.anim_time = 0;

    // Inicijalizacija particla
    for(int i = 0; i < MAX_PARTICLES; i++) {
        particles[i].active = 0;
    }

    // Inicijalizacija texture za prikaz
    rafgl_texture_init(&tex);

    glClearColor(0.0f, 0.0f, 0.0f, 1.0f);

    printf("Initialization complete!\n");
}

// Provera da li je pozicija na putanji (bela boja)
int is_walkable(int x, int y)
{
    if (map_path.data == NULL) return 1; // Ako nema mape, sve je prohodmo

    if (x < 0 || x >= map_path.width || y < 0 || y >= map_path.height)
        return 0;

    rafgl_pixel_rgb_t pixel = pixel_at_m(map_path, x, y);

    // Bela boja ili svetle nijanse su prohodne
    return (pixel.r > 200 && pixel.g > 200 && pixel.b > 200);
}

// Provera da li je igrač na žutom pikselu (nevidljiv)
int is_on_yellow(int x, int y)
{
    if (map_path.data == NULL) return 0;

    if (x < 0 || x >= map_path.width || y < 0 || y >= map_path.height)
        return 0;

    rafgl_pixel_rgb_t pixel = pixel_at_m(map_path, x, y);

    // Žuta boja (visok R, visok G, nizak B)
    return (pixel.r > 200 && pixel.g > 200 && pixel.b < 100);
}

// Custom funkcija za crtanje sprite-a sa transparencijom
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

            // Preskočiti crne ili skoro-crne piksele (transparentni)
            // I piksele sa alpha = 0
            if ((sampled.r > 10 || sampled.g > 10 || sampled.b > 10) && sampled.a > 10)
            {
                pixel_at_pm(raster, xi, yi) = sampled;
            }
        }
    }
}

// Funkcija za crtanje vinjete (senke/svetla) ispod igrača sa alpha blending
void draw_vignette(rafgl_raster_t *raster, int center_x, int center_y, int is_night)
{
    int x, y, radius;
    float distance, intensity, alpha;
    rafgl_pixel_rgb_t pixel, original;
    radius = is_night ? 50 : 30;  // Balanced radius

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
                // Normalizovana udaljenost (0.0 u centru, 1.0 na ivici)
                float normalized_dist = distance / radius;

                // Uzmi originalni piksel
                original = pixel_at_m(map_color, x, y);
                pixel = original;

                if(is_night)
                {
                    // Veoma blago osvetljenje - transparentno ali vidljivo
                    alpha = (1.0f - normalized_dist) * 0.85f;  // Povećano sa 0.15f
                    intensity = 1.0f + alpha * 0.8f;  // Povećano sa 0.3f
                    pixel.r = rafgl_saturatei(original.r * intensity);
                    pixel.g = rafgl_saturatei(original.g * intensity);
                    pixel.b = rafgl_saturatei(original.b * intensity);
                }
                else
                {
                    // Veoma blaga senka - transparentna ali vidljiva
                    alpha = (1.0f - normalized_dist) * 0.45f;  // Povećano sa 0.08f
                    intensity = 1.0f - alpha * 0.7f;  // Smanjenje svetlosti
                    pixel.r = rafgl_saturatei(original.r * intensity);
                    pixel.g = rafgl_saturatei(original.g * intensity);
                    pixel.b = rafgl_saturatei(original.b * intensity);
                }

                pixel_at_pm(raster, x, y) = pixel;
            }
        }
    }
}

// Funkcija za primenu noćnog efekta na celu mapu
void apply_night_filter(rafgl_raster_t *raster)
{
    int x, y;
    rafgl_pixel_rgb_t pixel;

    for(y = 0; y < raster->height; y++)
    {
        for(x = 0; x < raster->width; x++)
        {
            pixel = pixel_at_pm(raster, x, y);

            // Smanji osvetljenje i dodaj plavi ton
            pixel.r = pixel.r * 0.3f;
            pixel.g = pixel.g * 0.3f;
            pixel.b = pixel.b * 0.5f; // Plavi ton je jači

            pixel_at_pm(raster, x, y) = pixel;
        }
    }
}

void disable_night_filter(rafgl_raster_t *raster)
{
    rafgl_raster_copy(raster, &map_color_true);
}

// Funkcija za kreiranje particle u određenom pravcu
void spawn_particle(float x, float y, int direction)
{
    // Nađi prvu neaktivnu partiklu
    for(int i = 0; i < MAX_PARTICLES; i++) {
        if (!particles[i].active) {
            particles[i].x = x;
            particles[i].y = y;
            particles[i].lifetime = 1.0f; // 1 sekunda života
            particles[i].initial_lifetime = 1.0f;
            particles[i].active = 1;

            // Postavi brzinu na osnovu pravca
            float speed = 300.0f; // Brzina projektila
            switch(direction) {
                case 0: // Dole
                    particles[i].vx = 0;
                    particles[i].vy = speed;
                    break;
                case 1: // Gore
                    particles[i].vx = 0;
                    particles[i].vy = -speed;
                    break;
                case 2: // Levo
                    particles[i].vx = -speed;
                    particles[i].vy = 0;
                    break;
                case 3: // Desno
                    particles[i].vx = speed;
                    particles[i].vy = 0;
                    break;
            }

            // Boja - narandžasta/crvena za vatru
            particles[i].color.r = 255;
            particles[i].color.g = 150 + rand() % 100;
            particles[i].color.b = 0;
            particles[i].color.a = 255;

            break; // Kreiraj samo jednu partiklu
        }
    }
}

// Ažuriranje svih particla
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

            // Provera kolizije sa neprijateljem
            if (has_enemy && enemy.health > 0) {
                float dx = particles[i].x - enemy.x;
                float dy = particles[i].y - enemy.y;
                float distance = sqrtf(dx * dx + dy * dy);

                if (distance < enemy.size / 2) {
                    // Pogodak!
                    particles[i].active = 0;
                    enemy.hit = 1;
                    enemy.hit_time = 0.3f; // 0.3 sekunde crveno
                    enemy.health--;

                    if (enemy.health <= 0) {
                        // Enemy je mrtav - spawn powerup
                        powerup.x = enemy.x;
                        powerup.y = enemy.y;
                        powerup.active = 1;
                        powerup.anim_time = 0;
                    }
                    continue;
                }
            }

            // Smanji vreme života
            particles[i].lifetime -= delta_time;

            // Deaktiviraj ako je vreme isteklo
            if (particles[i].lifetime <= 0) {
                particles[i].active = 0;
            }
        }
    }
}

// Crtanje particla
void draw_particles(rafgl_raster_t *raster)
{
    for(int i = 0; i < MAX_PARTICLES; i++) {
        if (particles[i].active) {
            int x = (int)particles[i].x;
            int y = (int)particles[i].y;

            // Fade out efekat - providnost na osnovu preostalog vremena
            float fade = particles[i].lifetime / particles[i].initial_lifetime;

            // Veličina particle - postepeno se smanjuje
            int size = 3 + (int)(fade * 4); // Od 7 do 3 piksela

            rafgl_pixel_rgb_t color = particles[i].color;
            color.r *= fade;
            color.g *= fade;
            color.b *= fade;

            // Nacrtaj krug
            rafgl_raster_draw_circle(raster, x, y, size, color.rgba);

            // Nacrtaj svetliji centar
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

// Funkcija za crtanje skaliranog sprite-a sa transparencijom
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
            // Mapiranje koordinata sa scaled sprite-a na originalni
            float u = (float)(xi - x) / new_width;
            float v = (float)(yi - y) / new_height;

            // Bilinear sampling iz originalnog sprite-a
            rafgl_pixel_rgb_t sampled = rafgl_bilinear_sample(sprite, u, v);

            // Transparentnost - preskoči skoro-bele piksele (pozadina)
            if (sampled.r < 250 || sampled.g < 250 || sampled.b < 250) {
                pixel_at_pm(raster, xi, yi) = sampled;
            }
        }
    }
}

// Ažuriranje neprijatelja - prati igrača
void update_enemy(float delta_time)
{
    if (!has_enemy) return;

    // Ažuriraj hit efekat
    if (enemy.hit) {
        enemy.hit_time -= delta_time;
        if (enemy.hit_time <= 0) {
            enemy.hit = 0;
        }
    }

    // Ako je mrtav, ne radi ništa
    if (enemy.health <= 0) return;

    // Izračunaj pravac ka igraču
    float dx = player.x - enemy.x;
    float dy = player.y - enemy.y;
    float distance = sqrtf(dx * dx + dy * dy);

    // Provera kolizije sa igračem
    float collision_distance = (enemy.size + player_sheet.frame_width * player.scale) / 2;
    if (distance < collision_distance) {
        // Kolizija sa igračem - screenshake!
        shake_intensity = 10.0f;
        shake_duration = 0.3f;

        // Respawn enemy-a na drugoj poziciji
        enemy.x = 600.0f;
        enemy.y = 200.0f;
        enemy.health = 3;
        return;
    }

    // Ako je blizu igrača, povećaj veličinu, inače smanji
    if (distance < 150.0f) {
        enemy.target_size = 64.0f; // Blizu igrača - veliki
    } else {
        enemy.target_size = 32.0f; // Daleko od igrača - mali
    }

    // Smooth skaliranje
    if (enemy.size < enemy.target_size) {
        enemy.size += enemy.scale_speed * delta_time;
        if (enemy.size > enemy.target_size) enemy.size = enemy.target_size;
    } else if (enemy.size > enemy.target_size) {
        enemy.size -= enemy.scale_speed * delta_time;
        if (enemy.size < enemy.target_size) enemy.size = enemy.target_size;
    }

    // Normalizuj pravac
    if (distance > 1.0f) {
        dx /= distance;
        dy /= distance;

        // Pomeri neprijatelja ka igraču
        enemy.x += dx * enemy.speed * delta_time;
        enemy.y += dy * enemy.speed * delta_time;
    }
}

// Ažuriranje screen shake-a
void update_screen_shake(float delta_time)
{
    if (shake_duration > 0) {
        shake_duration -= delta_time;

        // Random offset
        shake_offset_x = (rand() % (int)(shake_intensity * 2)) - shake_intensity;
        shake_offset_y = (rand() % (int)(shake_intensity * 2)) - shake_intensity;

        if (shake_duration <= 0) {
            shake_offset_x = 0;
            shake_offset_y = 0;
        }
    }
}

void main_state_update(GLFWwindow *window, float delta_time, rafgl_game_data_t *game_data, void *args)
{
    float new_x = player.x;
    float new_y = player.y;
    int moving = 0;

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

    // Pucanje particla sa SPACE tasterom
    if (game_data->keys_pressed[RAFGL_KEY_SPACE])
    {
        // Spawn particle iz centra igrača
        float spawn_x = player.x + (has_player ? player_sheet.frame_width / 2 : 16);
        float spawn_y = player.y + (has_player ? player_sheet.frame_height / 2 : 16);
        spawn_particle(spawn_x, spawn_y, player.direction);
    }

    // Ažuriraj sve particle
    update_particles(delta_time);

    // Ažuriraj neprijatelja
    update_enemy(delta_time);

    // Ažuriraj screen shake
    update_screen_shake(delta_time);

    // Ažuriraj powerup animaciju
    if (powerup.active) {
        powerup.anim_time += delta_time * 3.0f; // Brzina rotacije

        // Provera kolizije sa igračem
        float dx = player.x - powerup.x;
        float dy = player.y - powerup.y;
        float distance = sqrtf(dx * dx + dy * dy);

        if (distance < 30.0f) {
            // Pokupio powerup!
            powerup.active = 0;
            player.powered_up = 1;
            player.scale = 1.5f; // Veći igrač
            player.speed = 120.0f; // Brži igrač
        }
    }

    // Kontrole kretanja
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

    // Provera kolizije sa putanjom samo ako imamo player sprite
    if (has_player) {
        int player_center_x = (int)(new_x + player_sheet.frame_width / 2);
        int player_center_y = (int)(new_y + player_sheet.frame_height / 2);

        // Ako igrač ima powerup, može svuda da hoda
        if (player.powered_up || is_walkable(player_center_x, player_center_y) || is_on_yellow(player_center_x, player_center_y))
        {
            player.x = new_x;
            player.y = new_y;
        }

        // Provera da li je igrač na žutom - postaje nevidljiv
        player_visible = !is_on_yellow(player_center_x, player_center_y);

    } else {
        player.x = new_x;
        player.y = new_y;
    }

    // Animacija sprite-a
    if (moving)
    {
        player.anim_time += delta_time;
        if (player.anim_time > 0.1f)  // 10 frejmova u sekundi
        {
            player.current_frame = (player.current_frame + 1) % 8;
            player.anim_time = 0.0f;
        }
    }
    else
    {
        player.current_frame = 0;  // Idle frame
        player.anim_time = 0.0f;
    }

    // Ograničenje pozicije na granice mape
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
    // Kopiranje mape u boji na raster (ovo resetuje raster na čistu mapu)
    if (map_color.data != NULL) {
        rafgl_raster_copy(&raster, &map_color);
    }

    // Nacrtaj vinjetu (senku ili svetlo) na raster
    if (player_visible) {
        int vignette_center_x = (int)(player.x + (has_player ? player_sheet.frame_width / 2 : 16));
        int vignette_center_y = (int)(player.y + (has_player ? player_sheet.frame_height / 2 : 16));

        // Noću - svetlosni efekat
        draw_vignette(&raster, vignette_center_x, vignette_center_y, night_mode);
    }

    // Nacrtaj sve particle
    draw_particles(&raster);

    // Nacrtaj powerup ako je aktivan
    if (powerup.active) {
        // Rotacija - koristi sin za bounce efekat
        float bounce = sinf(powerup.anim_time) * 3.0f;
        int powerup_size = 8;

        // Nacrtaj powerup kao mali beli luk
        if (has_enemy && enemy_sprite.data != NULL) {
            float scale = (float)powerup_size / enemy_sprite.width;
            int powerup_draw_x = (int)(powerup.x - powerup_size / 2);
            int powerup_draw_y = (int)(powerup.y - powerup_size / 2 + bounce);
            draw_scaled_sprite(&raster, &enemy_sprite, powerup_draw_x, powerup_draw_y, scale);
        } else {
            // Fallback - žuti kvadrat
            rafgl_raster_draw_rectangle(&raster,
                                       (int)(powerup.x - powerup_size / 2),
                                       (int)(powerup.y - powerup_size / 2 + bounce),
                                       powerup_size, powerup_size,
                                       rafgl_RGB(255, 255, 0));
        }
    }

    // Nacrtaj neprijatelja
    if (has_enemy && enemy.health > 0) {
        float scale = enemy.size / enemy_sprite.width;
        int enemy_draw_x = (int)(enemy.x - enemy.size / 2);
        int enemy_draw_y = (int)(enemy.y - enemy.size / 2);

        // Ako je pogođen, promeni privremeno na crvenu boju
        if (enemy.hit) {
            // Kreira se privremeni crveni raster
            rafgl_raster_t red_enemy;
            rafgl_raster_init(&red_enemy, enemy_sprite.width, enemy_sprite.height);

            for(int y = 0; y < enemy_sprite.height; y++) {
                for(int x = 0; x < enemy_sprite.width; x++) {
                    rafgl_pixel_rgb_t orig = pixel_at_m(enemy_sprite, x, y);
                    rafgl_pixel_rgb_t red;
                    red.r = rafgl_min_m(255, orig.r + 100);
                    red.g = rafgl_max_m(0, orig.g - 50);
                    red.b = rafgl_max_m(0, orig.b - 50);
                    red.a = orig.a;
                    pixel_at_m(red_enemy, x, y) = red;
                }
            }

            draw_scaled_sprite(&raster, &red_enemy, enemy_draw_x, enemy_draw_y, scale);
            rafgl_raster_cleanup(&red_enemy);
        } else {
            draw_scaled_sprite(&raster, &enemy_sprite, enemy_draw_x, enemy_draw_y, scale);
        }
    }

    // Iscrtavanje igrača ako je učitan I VIDLJIV (sa screen shake offsetom)
    if (player_visible) {
        if (has_player && player_sheet.sheet.data != NULL) {
            int sprite_x = player.current_frame;
            int sprite_y = player.direction;

            // Ako ima powerup, skaliraj sprite
            if (player.powered_up) {
                // Kreiraj skalirani sprite
                int scaled_width = (int)(player_sheet.frame_width * player.scale);
                int scaled_height = (int)(player_sheet.frame_height * player.scale);

                rafgl_raster_t temp_sprite;
                rafgl_raster_init(&temp_sprite, player_sheet.frame_width, player_sheet.frame_height);

                // Kopiraj trenutni frame
                for(int y = 0; y < player_sheet.frame_height; y++) {
                    for(int x = 0; x < player_sheet.frame_width; x++) {
                        pixel_at_m(temp_sprite, x, y) = pixel_at_m(player_sheet.sheet,
                            sprite_x * player_sheet.frame_width + x,
                            sprite_y * player_sheet.frame_height + y);
                    }
                }

                draw_scaled_sprite(&raster, &temp_sprite,
                                  (int)player.x + shake_offset_x,
                                  (int)player.y + shake_offset_y,
                                  player.scale);
                rafgl_raster_cleanup(&temp_sprite);
            } else {
                // Normalno crtanje
                draw_sprite_with_transparency(&raster, &player_sheet,
                                             sprite_x, sprite_y,
                                             (int)player.x + shake_offset_x,
                                             (int)player.y + shake_offset_y);
            }
        } else {
            // Ako nema sprite-a, nacrtaj kvadrat kao placeholder
            rafgl_raster_draw_rectangle(&raster,
                                        (int)player.x + shake_offset_x,
                                        (int)player.y + shake_offset_y,
                                        32, 32, rafgl_RGB(255, 0, 0));
        }
    }

    // Prikaz kontrola
    char info_text[128];
    sprintf(info_text, "WASD - Move | SPACE - Shoot | N - Night | HP: %d | %s",
            enemy.health,
            player.powered_up ? "POWERED UP!" : "Normal");
    rafgl_raster_draw_string(&raster, info_text, 10, 10,
                            rafgl_RGB(255, 255, 255), RAFGL_FONT_SMALL);

    if (!has_player) {
        rafgl_raster_draw_string(&raster, "Player sprite missing - using red square",
                                10, 30, rafgl_RGB(255, 255, 0), RAFGL_FONT_SMALL);
    }

    rafgl_raster_draw_string(&raster, "Yellow = Hidden | White = Visible",
                            10, 50, rafgl_RGB(200, 200, 200), RAFGL_FONT_SMALL);

    // Učitavanje rastera u teksturu i prikaz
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