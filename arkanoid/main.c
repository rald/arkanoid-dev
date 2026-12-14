#include <SDL.h>
#include <math.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

enum {
    WIN_W = 800, WIN_H = 600, FPS = 60, FRAME_MS = 1000 / FPS,
    ROWS = 5, COLS = 10, BRICK_W = 68, BRICK_H = 22, BRICK_GAP = 6, BRICK_TOP = 64,
    PADDLE_W = 110, PADDLE_H = 14, PADDLE_Y = WIN_H - 42, BALL_SIZE = 12
};

typedef struct { float x, y, w, h; } Rect;
typedef struct { Rect r; bool alive; Uint8 rgb[3]; } Brick;
typedef struct {
    Rect paddle, ball;
    float vx, vy, speed, score_from, score_to, score_t, disp_score;
    Brick bricks[ROWS][COLS];
    int score, lives, left, state;
    bool stuck;
} Game;

static const Uint8 DIGITS[10][5] = {
    {7,5,5,5,7}, {2,6,2,2,7}, {7,1,7,4,7}, {7,1,7,1,7}, {5,5,7,1,1},
    {7,4,7,1,7}, {7,4,7,5,7}, {7,1,1,1,1}, {7,5,7,5,7}, {7,5,7,1,7}
};

static float clampf(float v, float lo, float hi) { return v < lo ? lo : (v > hi ? hi : v); }
static bool hit(Rect a, Rect b) { return a.x < b.x + b.w && a.x + a.w > b.x && a.y < b.y + b.h && a.y + a.h > b.y; }

static void draw_rect(SDL_Renderer *ren, Rect r, Uint8 cr, Uint8 cg, Uint8 cb) {
    SDL_Rect sr = {(int)lroundf(r.x), (int)lroundf(r.y), (int)lroundf(r.w), (int)lroundf(r.h)};
    SDL_SetRenderDrawColor(ren, cr, cg, cb, 255);
    SDL_RenderFillRect(ren, &sr);
}

static void draw_hud(SDL_Renderer *ren, int score, int lives) {
    char buf[16];
    int n = snprintf(buf, sizeof(buf), "%05d", score < 0 ? 0 : (score > 99999 ? 99999 : score));
    for (int i = 0; i < n; ++i) {
        int d = buf[i] - '0';
        for (int r = 0; r < 5; ++r)
            for (int c = 0; c < 3; ++c)
                if (DIGITS[d][r] & (1 << (2 - c)))
                    draw_rect(ren, (Rect){24.0f + i * 16.0f + c * 4.0f, 16.0f + r * 4.0f, 4.0f, 4.0f}, 235, 240, 250);
    }
    for (int i = 0; i < lives; ++i)
        draw_rect(ren, (Rect){WIN_W - 24.0f - (i + 1) * 26.0f + 4.0f, 22.0f, 22.0f, 8.0f}, 235, 87, 87);
    draw_rect(ren, (Rect){0.0f, 46.0f, WIN_W, 1.0f}, 42, 46, 62);
}

static void reset_ball(Game *g) {
    float deg = 15.0f + (float)rand() / (float)RAND_MAX * 35.0f;
    if (rand() & 1) deg = -deg;
    float a = deg * (3.14159265f / 180.0f);
    g->ball = (Rect){g->paddle.x + (PADDLE_W - BALL_SIZE) * 0.5f, PADDLE_Y - BALL_SIZE - 2.0f, BALL_SIZE, BALL_SIZE};
    g->speed = 380.0f;
    g->vx = g->speed * sinf(a);
    g->vy = -g->speed * cosf(a);
    g->stuck = true;
}

static void init_game(Game *g) {
    static const Uint8 pal[ROWS][3] = {
        {235, 87, 87}, {242, 153, 74}, {242, 201, 76}, {47, 128, 237}, {39, 174, 96}
    };
    float x0 = (WIN_W - (COLS * BRICK_W + (COLS - 1) * BRICK_GAP)) * 0.5f;
    *g = (Game){.paddle = {(WIN_W - PADDLE_W) * 0.5f, PADDLE_Y, PADDLE_W, PADDLE_H}, .lives = 3, .left = ROWS * COLS, .score_t = 1.0f};
    for (int r = 0; r < ROWS; ++r)
        for (int c = 0; c < COLS; ++c)
            g->bricks[r][c] = (Brick){
                {x0 + c * (BRICK_W + BRICK_GAP), BRICK_TOP + r * (BRICK_H + BRICK_GAP), BRICK_W, BRICK_H},
                true, {pal[r][0], pal[r][1], pal[r][2]}
            };
    reset_ball(g);
}

static void update(Game *g, float dt, const Uint8 *k) {
    if (g->score_t < 1.0f) {
        g->score_t = fminf(1.0f, g->score_t + dt * 2.5f);
        float ease = 1.0f - powf(1.0f - g->score_t, 3.0f);
        g->disp_score = g->score_from + (g->score_to - g->score_from) * ease;
    } else {
        g->disp_score = (float)g->score;
    }
    if (g->state) return;
    float dir = (float)((k[SDL_SCANCODE_RIGHT] || k[SDL_SCANCODE_D]) - (k[SDL_SCANCODE_LEFT] || k[SDL_SCANCODE_A]));
    g->paddle.x = clampf(g->paddle.x + dir * 560.0f * dt, 0.0f, WIN_W - PADDLE_W);
    if (g->stuck) {
        g->ball.x = g->paddle.x + (PADDLE_W - BALL_SIZE) * 0.5f;
        g->ball.y = g->paddle.y - BALL_SIZE - 2.0f;
        if (k[SDL_SCANCODE_SPACE] || k[SDL_SCANCODE_UP] || k[SDL_SCANCODE_W]) g->stuck = false;
        else return;
    }

    for (int s = 0; s < 2 && !g->state; ++s) {
        g->ball.x += g->vx * (dt * 0.5f);
        g->ball.y += g->vy * (dt * 0.5f);

        if (g->ball.x < 0.0f) { g->ball.x = 0.0f; g->vx = fabsf(g->vx); }
        else if (g->ball.x + BALL_SIZE > WIN_W) { g->ball.x = WIN_W - BALL_SIZE; g->vx = -fabsf(g->vx); }
        if (g->ball.y < 47.0f) { g->ball.y = 47.0f; g->vy = fabsf(g->vy); }
        if (g->ball.y > WIN_H) {
            if (--g->lives <= 0) { g->lives = 0; g->state = 2; }
            else reset_ball(g);
            break;
        }

        if (g->vy > 0.0f && hit(g->ball, g->paddle)) {
            float off = clampf(((g->ball.x + BALL_SIZE * 0.5f) - (g->paddle.x + PADDLE_W * 0.5f)) / (PADDLE_W * 0.5f), -1.0f, 1.0f);
            float a = off * (60.0f * 3.14159265f / 180.0f);
            g->speed = fminf(g->speed + 10.0f, 660.0f);
            g->vx = g->speed * sinf(a);
            g->vy = -g->speed * cosf(a);
            g->ball.y = g->paddle.y - BALL_SIZE - 0.5f;
        }

        for (int r = 0; r < ROWS; ++r) {
            for (int c = 0; c < COLS; ++c) {
                Brick *b = &g->bricks[r][c];
                if (!b->alive || !hit(g->ball, b->r)) continue;
                b->alive = false;
                g->score += (ROWS - r) * 10;
                g->score_from = g->disp_score;
                g->score_to = (float)g->score;
                g->score_t = 0.0f;
                float ox = fminf(g->ball.x + BALL_SIZE - b->r.x, b->r.x + b->r.w - g->ball.x);
                float oy = fminf(g->ball.y + BALL_SIZE - b->r.y, b->r.y + b->r.h - g->ball.y);
                if (ox < oy) g->vx = (g->ball.x < b->r.x) ? -fabsf(g->vx) : fabsf(g->vx);
                else g->vy = (g->ball.y < b->r.y) ? -fabsf(g->vy) : fabsf(g->vy);
                if (--g->left <= 0) g->state = 1;
                goto next_step;
            }
        }
next_step:;
    }
}

static void render(SDL_Renderer *ren, const Game *g) {
    SDL_SetRenderDrawColor(ren, 18, 20, 28, 255);
    SDL_RenderClear(ren);
    draw_hud(ren, (int)lroundf(g->disp_score), g->lives);
    for (int r = 0; r < ROWS; ++r)
        for (int c = 0; c < COLS; ++c)
            if (g->bricks[r][c].alive)
                draw_rect(ren, g->bricks[r][c].r, g->bricks[r][c].rgb[0], g->bricks[r][c].rgb[1], g->bricks[r][c].rgb[2]);
    draw_rect(ren, g->paddle, 235, 240, 250);
    draw_rect(ren, g->ball, 255, 255, 255);
    SDL_RenderPresent(ren);
}

int main(int argc, char *argv[]) {
    (void)argc; (void)argv;
    srand((unsigned int)time(NULL));
    if (SDL_Init(SDL_INIT_VIDEO) != 0) return 1;
    SDL_Window *win = SDL_CreateWindow("Arkanoid", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, WIN_W, WIN_H, 0);
    SDL_Renderer *ren = win ? SDL_CreateRenderer(win, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC) : NULL;
    if (!ren && win) ren = SDL_CreateRenderer(win, -1, SDL_RENDERER_SOFTWARE);
    if (!ren) { if (win) SDL_DestroyWindow(win); SDL_Quit(); return 1; }

    Game g;
    init_game(&g);
    char title[128];
    Uint32 last = SDL_GetTicks();

    for (bool run = true; run;) {
        Uint32 now = SDL_GetTicks();
        float dt = fminf((now - last) / 1000.0f, 0.05f);
        last = now;

        for (SDL_Event e; SDL_PollEvent(&e);) {
            if (e.type == SDL_QUIT || (e.type == SDL_KEYDOWN && e.key.keysym.scancode == SDL_SCANCODE_ESCAPE)) run = false;
            else if (e.type == SDL_KEYDOWN && !e.key.repeat && e.key.keysym.scancode == SDL_SCANCODE_R) init_game(&g);
        }

        update(&g, dt, SDL_GetKeyboardState(NULL));
        if (g.state == 1) snprintf(title, sizeof(title), "Arkanoid - YOU WIN! Score: %d | R to Restart", g.score);
        else if (g.state == 2) snprintf(title, sizeof(title), "Arkanoid - GAME OVER | Score: %d | R to Restart", g.score);
        else snprintf(title, sizeof(title), "Arkanoid | Score: %d | Lives: %d | Space/W/Up to Launch, R to Reset", g.score, g.lives);
        SDL_SetWindowTitle(win, title);
        render(ren, &g);

        Uint32 elapsed = SDL_GetTicks() - now;
        if (elapsed < FRAME_MS) SDL_Delay(FRAME_MS - elapsed);
    }

    SDL_DestroyRenderer(ren);
    SDL_DestroyWindow(win);
    SDL_Quit();
    return 0;
}
