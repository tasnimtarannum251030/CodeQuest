#include "raylib.h"
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <time.h>
#include <math.h>

#define SCREEN_WIDTH 800
#define SCREEN_HEIGHT 600
#define TILE_SIZE 40
#define MAP_ROWS (SCREEN_HEIGHT / TILE_SIZE) // 15 rows
#define MAP_COLS (SCREEN_WIDTH / TILE_SIZE)  // 20 cols
#define MAX_ITEMS 10
#define NUM_QUESTIONS 26
#define NUM_CHOICES 4
#define TOTAL_LEVELS 3
#define MAX_PLAYERS 10
#define NAME_LEN 32
#define NUM_CROCS 3

typedef struct {
    Rectangle bounds;
    bool collected;
} Collectible;

typedef struct {
    Rectangle bounds;
    bool active;
    int hp;
    bool isBoss;
    float speed;
} EnemyBug;

typedef struct {
    Rectangle bounds;
    float dirX;
    float dirY;
    float speed;
} Crocodile;

typedef struct {
    const char *prompt;
    const char *choices[NUM_CHOICES];
    int correctIndex; // 0 to 3
    const char *hint;
} QuizQuestion;

static void ShuffleQuestions(QuizQuestion q[], int count)
{
    for (int i = count - 1; i > 0; i--)
    {
        int j = rand() % (i + 1);
        QuizQuestion temp = q[i];
        q[i] = q[j];
        q[j] = temp;
    }
}

static bool HitsObstacle(Rectangle box, int map[MAP_ROWS][MAP_COLS])
{
    for (int r = 0; r < MAP_ROWS; r++)
    {
        for (int c = 0; c < MAP_COLS; c++)
        {
            if (map[r][c] == 1)
            {
                Rectangle obsRect = {
                    (float)(c * TILE_SIZE),
                    (float)(r * TILE_SIZE),
                    (float)TILE_SIZE,
                    (float)TILE_SIZE
                };

                if (CheckCollisionRecs(box, obsRect))
                {
                    return true;
                }
            }
        }
    }
    return false;
}

static bool IsPlayerInWater(int level, Rectangle box, int map[MAP_ROWS][MAP_COLS])
{
    if (level != 2) return false;

    int centerCol = (int)((box.x + box.width / 2.0f) / TILE_SIZE);
    int centerRow = (int)((box.y + box.height / 2.0f) / TILE_SIZE);

    if (centerRow >= 0 && centerRow < MAP_ROWS && centerCol >= 0 && centerCol < MAP_COLS)
    {
        return (map[centerRow][centerCol] == 2);
    }
    return false;
}

static void DrawNightWelcomeBackground(float timeSec)
{
    DrawRectangle(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, (Color){ 10, 14, 34, 255 });
    DrawRectangle(0, 220, SCREEN_WIDTH, 220, (Color){ 16, 22, 48, 255 });
    DrawRectangle(0, 440, SCREEN_WIDTH, 160, (Color){ 20, 28, 56, 255 });

    int starX[22] = { 45, 110, 175, 240, 310, 390, 465, 530, 610, 740, 70, 150, 285, 355, 430, 515, 595, 680, 760, 95, 490, 715 };
    int starY[22] = { 42, 85, 35, 95, 50, 30, 78, 44, 62, 55, 145, 175, 130, 165, 120, 150, 180, 140, 170, 225, 210, 235 };
    for (int i = 0; i < 22; i++)
    {
        float pulse = sinf(timeSec * 3.0f + (float)i * 0.9f);
        int sz = (pulse > 0.35f) ? 4 : 2;
        Color c = (i % 3 == 0) ? GOLD : ((i % 2 == 0) ? SKYBLUE : RAYWHITE);
        DrawRectangle(starX[i], starY[i], sz, sz, c);
    }

    DrawCircle(675, 95, 38.0f, (Color){ 255, 244, 180, 45 });
    DrawCircle(675, 95, 28.0f, (Color){ 252, 240, 175, 255 });
    DrawCircle(687, 87, 24.0f, (Color){ 10, 14, 34, 255 });

    const char *symbols[10] = { "{ }", "int", ";", "%d", "for()", "if()", "#include", "char", "[]", "return" };
    float baseX[10] = { 65, 160, 265, 560, 665, 725, 85, 610, 130, 685 };
    float baseY[10] = { 115, 210, 95, 195, 250, 310, 330, 360, 415, 410 };
    Color symColors[10] = { SKYBLUE, GREEN, GOLD, MAGENTA, ORANGE, LIME, SKYBLUE, YELLOW, PINK, GREEN };

    for (int i = 0; i < 10; i++)
    {
        float driftX = cosf(timeSec * 1.1f + (float)i) * 8.0f;
        float driftY = sinf(timeSec * 1.6f + (float)i * 1.3f) * 10.0f;
        DrawText(symbols[i], (int)(baseX[i] + driftX), (int)(baseY[i] + driftY), 20, symColors[i]);
    }

    DrawRectangle(0, 515, SCREEN_WIDTH, 85, (Color){ 14, 28, 32, 255 });
    for (int tx = -10; tx < SCREEN_WIDTH + 30; tx += 46)
    {
        float sway = sinf(timeSec * 1.4f + (float)tx * 0.05f) * 2.0f;
        int cx = tx + 20 + (int)sway;
        int baseTreeY = 520;

        DrawRectangle(cx - 4, baseTreeY - 12, 8, 18, (Color){ 36, 24, 22, 255 });
        DrawTriangle(
            (Vector2){ (float)cx, (float)(baseTreeY - 68) },
            (Vector2){ (float)(cx - 18), (float)(baseTreeY - 38) },
            (Vector2){ (float)(cx + 18), (float)(baseTreeY - 38) },
            (Color){ 22, 54, 48, 255 }
        );
        DrawTriangle(
            (Vector2){ (float)cx, (float)(baseTreeY - 50) },
            (Vector2){ (float)(cx - 22), (float)(baseTreeY - 12) },
            (Vector2){ (float)(cx + 22), (float)(baseTreeY - 12) },
            (Color){ 16, 42, 38, 255 }
        );
    }
}

static void DrawWorldMap(int level, int map[MAP_ROWS][MAP_COLS], float timeSec)
{
    for (int r = 0; r < MAP_ROWS; r++)
    {
        for (int c = 0; c < MAP_COLS; c++)
        {
            float x = (float)(c * TILE_SIZE);
            float y = (float)(r * TILE_SIZE);
            int tileID = map[r][c];

            if (level == 1) // Bloom Meadow
            {
                DrawRectangle((int)x, (int)y, TILE_SIZE, TILE_SIZE, (Color){ 118, 186, 99, 255 });
                if ((r + c) % 3 == 0)
                {
                    DrawRectangle((int)x + 6, (int)y + 8, 4, 4, (Color){ 104, 170, 85, 255 });
                }
                if ((r * c) % 5 == 1)
                {
                    DrawRectangle((int)x + 22, (int)y + 26, 3, 3, (Color){ 132, 198, 114, 255 });
                }

                if (tileID == 3) // Dirt path
                {
                    DrawRectangle((int)x, (int)y, TILE_SIZE, TILE_SIZE, (Color){ 220, 185, 115, 255 });
                    DrawRectangle((int)x + 2, (int)y + 2, TILE_SIZE - 4, TILE_SIZE - 4, (Color){ 226, 194, 126, 255 });
                }
                else if (tileID == 4) // Yellow flowers
                {
                    DrawCircle((int)x + 12, (int)y + 12, 3.0f, GOLD);
                    DrawCircle((int)x + 12, (int)y + 12, 1.5f, YELLOW);
                    DrawCircle((int)x + 28, (int)y + 24, 3.0f, GOLD);
                    DrawCircle((int)x + 28, (int)y + 24, 1.5f, YELLOW);
                }
                else if (tileID == 5) // Red flowers
                {
                    DrawCircle((int)x + 18, (int)y + 15, 3.0f, RED);
                    DrawCircle((int)x + 18, (int)y + 15, 1.5f, ORANGE);
                    DrawCircle((int)x + 28, (int)y + 28, 3.0f, RED);
                    DrawCircle((int)x + 28, (int)y + 28, 1.5f, ORANGE);
                }
                else if (tileID == 1) // Tree obstacle
                {
                    DrawRectangle((int)x + 15, (int)y + 22, 10, 16, (Color){ 105, 55, 30, 255 });
                    DrawCircle((int)(x + 20), (int)(y + 14), 20.0f, (Color){ 21, 75, 42, 255 });
                    DrawCircle((int)(x + 14), (int)(y + 10), 14.0f, (Color){ 30, 95, 55, 255 });
                    DrawCircle((int)(x + 26), (int)(y + 12), 15.0f, (Color){ 43, 115, 70, 255 });
                }
            }
            else if (level == 2) // Crystal Creek
            {
                DrawRectangle((int)x, (int)y, TILE_SIZE, TILE_SIZE, (Color){ 130, 142, 150, 255 });
                DrawRectangleLines((int)x, (int)y, TILE_SIZE, TILE_SIZE, (Color){ 105, 115, 122, 255 });

                if (tileID == 3)
                {
                    DrawRectangle((int)x, (int)y, TILE_SIZE, TILE_SIZE, (Color){ 110, 118, 126, 255 });
                    DrawRectangle((int)x + 5, (int)y + 5, TILE_SIZE - 10, TILE_SIZE - 10, (Color){ 120, 128, 136, 255 });
                }
                else if (tileID == 4)
                {
                    DrawRectangle((int)x, (int)y, TILE_SIZE, TILE_SIZE, (Color){ 140, 110, 85, 255 });
                    DrawRectangle((int)x + 3, (int)y + 3, TILE_SIZE - 6, TILE_SIZE - 6, (Color){ 148, 118, 92, 255 });
                }
                else if (tileID == 2)
                {
                    DrawRectangle((int)x, (int)y, TILE_SIZE, TILE_SIZE, (Color){ 38, 118, 185, 255 });

                    int flowShift = ((int)(timeSec * 28.0f) + r * 7 + c * 5) % TILE_SIZE;
                    int waveX1 = (int)x + flowShift;
                    if (waveX1 + 12 > (int)x + TILE_SIZE) waveX1 = (int)x + 2;
                    DrawRectangle(waveX1, (int)y + 10, 12, 2, (Color){ 115, 195, 245, 220 });

                    int flowShift2 = ((int)(timeSec * 22.0f) + c * 11 + r * 3) % TILE_SIZE;
                    int waveX2 = (int)x + flowShift2;
                    if (waveX2 + 10 > (int)x + TILE_SIZE) waveX2 = (int)x + 4;
                    DrawRectangle(waveX2, (int)y + 27, 10, 2, (Color){ 75, 165, 225, 200 });
                }
                else if (tileID == 5)
                {
                    DrawRectangle((int)x, (int)y, TILE_SIZE, TILE_SIZE, (Color){ 115, 80, 50, 255 });
                    for (int i = 2; i < TILE_SIZE; i += 8)
                    {
                        DrawLine((int)x, (int)y + i, (int)x + TILE_SIZE, (int)y + i, (Color){ 80, 52, 30, 255 });
                    }
                    DrawRectangleLines((int)x, (int)y, TILE_SIZE, TILE_SIZE, (Color){ 60, 40, 20, 255 });
                }
                else if (tileID == 1)
                {
                    DrawRectangle((int)x + 4, (int)y + 4, TILE_SIZE - 8, TILE_SIZE - 8, (Color){ 70, 75, 82, 255 });
                    DrawRectangleLines((int)x + 4, (int)y + 4, TILE_SIZE - 8, TILE_SIZE - 8, (Color){ 50, 55, 60, 255 });
                    DrawCircle((int)(x + 20), (int)(y + 20), 12.0f, (Color){ 85, 90, 98, 255 });
                    DrawCircle((int)(x + 28), (int)(y + 14), 6.0f, (Color){ 105, 110, 118, 255 });
                }
            }
            else // Level 3: Starry Hollow
            {
                DrawRectangle((int)x, (int)y, TILE_SIZE, TILE_SIZE, (Color){ 20, 24, 52, 255 });
                if ((r + c) % 3 == 0)
                {
                    DrawRectangle((int)x + 14, (int)y + 10, 3, 3, (Color){ 15, 18, 42, 255 });
                }

                if (tileID == 3)
                {
                    DrawCircle((int)x + 12, (int)y + 20, 4.0f, (Color){ 130, 90, 190, 255 });
                    DrawRectangle((int)x + 11, (int)y + 21, 2, 5, WHITE);
                    DrawCircle((int)x + 24, (int)y + 14, 5.0f, (Color){ 80, 140, 240, 255 });
                    DrawRectangle((int)x + 23, (int)y + 15, 2, 6, WHITE);
                }
                else if (tileID == 4)
                {
                    DrawCircle((int)x + 8, (int)y + 8, 2.0f, GOLD);
                    DrawCircle((int)x + 24, (int)y + 26, 3.0f, YELLOW);
                    DrawCircle((int)x + 24, (int)y + 26, 1.0f, WHITE);
                }
                else if (tileID == 1)
                {
                    DrawRectangle((int)x + 14, (int)y + 20, 12, 18, (Color){ 54, 32, 68, 255 });
                    DrawCircle((int)(x + 20), (int)(y + 14), 21.0f, (Color){ 62, 34, 98, 255 });
                    DrawCircle((int)(x + 12), (int)(y + 10), 14.0f, (Color){ 82, 44, 118, 255 });
                    DrawCircle((int)(x + 28), (int)(y + 12), 15.0f, (Color){ 94, 55, 138, 255 });
                    DrawCircle((int)x + 15, (int)y + 12, 1.5f, MAGENTA);
                    DrawCircle((int)x + 24, (int)y + 18, 1.5f, SKYBLUE);
                }
            }
        }
    }
}

static void DrawCrocodiles(const Crocodile crocs[], int count, float timeSec)
{
    for (int i = 0; i < count; i++)
    {
        int cx = (int)(crocs[i].bounds.x + crocs[i].bounds.width / 2.0f);
        int cy = (int)(crocs[i].bounds.y + crocs[i].bounds.height / 2.0f);
        int dir = (crocs[i].dirX >= 0.0f) ? 1 : -1;
        float tailWag = sinf(timeSec * 8.0f + (float)i) * 3.0f;

        DrawEllipseLines(cx, cy + 4, 20.0f, 9.0f, (Color){ 170, 230, 255, 180 });

        DrawTriangle(
            (Vector2){ (float)(cx - dir * 22), (float)(cy + (int)tailWag) },
            (Vector2){ (float)(cx - dir * 10), (float)(cy - 5) },
            (Vector2){ (float)(cx - dir * 10), (float)(cy + 5) },
            (Color){ 34, 115, 48, 255 }
        );
        DrawRectangle(cx - 11, cy - 6, 22, 12, (Color){ 44, 140, 58, 255 });
        DrawRectangle(dir > 0 ? cx + 8 : cx - 18, cy - 4, 10, 8, (Color){ 52, 155, 65, 255 });

        DrawRectangle(cx - 6, cy - 8, 3, 2, DARKGREEN);
        DrawRectangle(cx, cy - 8, 3, 2, DARKGREEN);
        DrawRectangle(cx + 5, cy - 8, 3, 2, DARKGREEN);

        int eyeX = cx + dir * 7;
        DrawCircle(eyeX, cy - 5, 2.5f, YELLOW);
        DrawCircle(eyeX, cy - 5, 1.2f, BLACK);
        DrawPixel(cx + dir * 14, cy + 2, WHITE);
        DrawPixel(cx + dir * 17, cy + 2, WHITE);
    }
}

static void DrawCuteStrawberry(int cx, int cy, float bob)
{
    int y = cy + (int)bob;

    DrawEllipse(cx, cy + 12, 8.0f, 3.0f, (Color){ 0, 0, 0, 55 });

    DrawCircle(cx - 4, y, 6.5f, (Color){ 235, 45, 65, 255 });
    DrawCircle(cx + 4, y, 6.5f, (Color){ 220, 35, 55, 255 });
    DrawTriangle(
        (Vector2){ (float)(cx - 10), (float)(y + 1) },
        (Vector2){ (float)(cx + 10), (float)(y + 1) },
        (Vector2){ (float)cx, (float)(y + 12) },
        (Color){ 225, 38, 58, 255 }
    );

    DrawCircle(cx - 5, y - 1, 2.0f, (Color){ 255, 180, 190, 220 });
    DrawCircle(cx - 2, y + 4, 1.1f, GOLD);
    DrawCircle(cx + 3, y + 4, 1.1f, GOLD);
    DrawCircle(cx, y + 8, 1.1f, GOLD);

    DrawLine(cx, y - 6, cx + 1, y - 11, (Color){ 75, 145, 45, 255 });
    DrawTriangle(
        (Vector2){ (float)(cx - 9), (float)(y - 6) },
        (Vector2){ (float)cx, (float)(y - 9) },
        (Vector2){ (float)(cx - 2), (float)(y - 3) },
        (Color){ 85, 195, 55, 255 }
    );
    DrawTriangle(
        (Vector2){ (float)(cx + 9), (float)(y - 6) },
        (Vector2){ (float)cx, (float)(y - 9) },
        (Vector2){ (float)(cx + 2), (float)(y - 3) },
        (Color){ 70, 175, 45, 255 }
    );
}

static void DrawCuteCrystal(int cx, int cy, float bob)
{
    int y = cy + (int)bob;

    DrawCircle(cx, y, 13.0f, (Color){ 80, 210, 255, 55 });

    Vector2 top = { (float)cx, (float)(y - 12) };
    Vector2 topLeft = { (float)(cx - 8), (float)(y - 4) };
    Vector2 topRight = { (float)(cx + 8), (float)(y - 4) };
    Vector2 botLeft = { (float)(cx - 6), (float)(y + 9) };
    Vector2 botRight = { (float)(cx + 6), (float)(y + 9) };
    Vector2 bottom = { (float)cx, (float)(y + 13) };

    DrawTriangle(top, topLeft, topRight, (Color){ 130, 230, 255, 255 });
    DrawTriangle(topLeft, botLeft, topRight, (Color){ 65, 185, 245, 255 });
    DrawTriangle(topRight, botLeft, botRight, (Color){ 40, 145, 215, 255 });
    DrawTriangle(botLeft, bottom, botRight, (Color){ 28, 110, 180, 255 });

    DrawCircle(cx - 3, y - 5, 2.2f, WHITE);
    DrawLine(cx + 6, y - 9, cx + 10, y - 9, WHITE);
    DrawLine(cx + 8, y - 11, cx + 8, y - 7, WHITE);
}

static void DrawCuteStar(int cx, int cy, float bob)
{
    int y = cy + (int)bob;

    DrawCircle(cx, y, 13.0f, (Color){ 255, 215, 60, 60 });

    DrawTriangle(
        (Vector2){ (float)cx, (float)(y - 12) },
        (Vector2){ (float)(cx - 11), (float)(y + 7) },
        (Vector2){ (float)(cx + 11), (float)(y + 7) },
        GOLD
    );
    DrawTriangle(
        (Vector2){ (float)cx, (float)(y + 13) },
        (Vector2){ (float)(cx - 11), (float)(y - 5) },
        (Vector2){ (float)(cx + 11), (float)(y - 5) },
        (Color){ 255, 200, 35, 255 }
    );

    DrawCircle(cx, y, 4.5f, YELLOW);
    DrawCircle(cx - 2, y - 2, 1.8f, WHITE);
}

static void DrawCollectibles(int level, const Collectible items[], int count, float timeSec)
{
    for (int i = 0; i < count; i++)
    {
        if (!items[i].collected)
        {
            int cx = (int)(items[i].bounds.x + items[i].bounds.width / 2.0f);
            int cy = (int)(items[i].bounds.y + items[i].bounds.height / 2.0f);
            float bob = sinf(timeSec * 4.0f + (float)i) * 2.5f;

            if (level == 1)
            {
                DrawCuteStrawberry(cx, cy, bob);
            }
            else if (level == 2)
            {
                DrawCuteCrystal(cx, cy, bob);
            }
            else
            {
                DrawCuteStar(cx, cy, bob);
            }
        }
    }
}

static void DrawCaterpillar(Rectangle box, float timeSec)
{
    int cx = (int)(box.x + box.width / 2.0f);
    int cy = (int)(box.y + box.height / 2.0f);

    const char *segCode[4] = { "{ }", "0", "1", ";" };
    Color segColors[4] = {
        (Color){ 155, 35, 95, 255 },
        (Color){ 120, 45, 165, 255 },
        (Color){ 85, 65, 195, 255 },
        (Color){ 55, 125, 185, 255 }
    };

    for (int s = 3; s >= 1; s--)
    {
        float wiggleY = sinf(timeSec * 7.0f + (float)s * 1.1f) * 4.0f;
        int sx = cx - s * 15;
        int sy = cy + (int)wiggleY;

        DrawLine(sx - 5, sy + 10, sx - 7, sy + 16, YELLOW);
        DrawLine(sx + 5, sy + 10, sx + 7, sy + 16, YELLOW);

        DrawCircle(sx, sy, 13.0f - (float)s, segColors[s]);
        DrawCircleLines(sx, sy, 13.0f - (float)s, SKYBLUE);
        DrawText(segCode[s], sx - 4, sy - 6, 12, WHITE);
    }

    DrawCircle(cx, cy, 16.0f, segColors[0]);
    DrawCircleLines(cx, cy, 16.0f, GOLD);

    DrawCircle(cx + 4, cy - 4, 3.5f, WHITE);
    DrawCircle(cx + 10, cy - 4, 3.5f, WHITE);
    DrawCircle(cx + 5, cy - 4, 1.8f, RED);
    DrawCircle(cx + 11, cy - 4, 1.8f, RED);

    DrawLine(cx - 2, cy - 15, cx - 9, cy - 26, GOLD);
    DrawLine(cx + 5, cy - 15, cx + 12, cy - 26, GOLD);
    DrawText("</>", cx - 12, cy - 40, 13, GOLD);
    DrawText("CATERPILLAR", cx - 38, cy + 20, 11, YELLOW);
}

static void DrawCodingBug(EnemyBug bug)
{
    if (!bug.active) return;

    int cx = (int)(bug.bounds.x + bug.bounds.width / 2.0f);
    int cy = (int)(bug.bounds.y + bug.bounds.height / 2.0f);
    float radius = bug.isBoss ? 24.0f : 16.0f;
    Color bodyColor = bug.isBoss ? MAROON : PURPLE;

    DrawCircle(cx, cy, radius, bodyColor);
    if (bug.isBoss)
    {
        DrawCircleLines(cx, cy, radius + 3.0f, GOLD);
    }
    DrawCircle(cx - 5, cy - 3, 3.0f, WHITE);
    DrawCircle(cx + 5, cy - 3, 3.0f, WHITE);
    DrawCircle(cx - 5, cy - 3, 1.5f, BLACK);
    DrawCircle(cx + 5, cy - 3, 1.5f, BLACK);
    DrawLine(cx - 6, cy - (int)radius + 2, cx - 12, cy - (int)radius - 7, GOLD);
    DrawLine(cx + 6, cy - (int)radius + 2, cx + 12, cy - (int)radius - 7, GOLD);
    DrawText(bug.isBoss ? "BIG BOSS BUG" : "BUG", cx - (bug.isBoss ? 42 : 14), cy + (int)radius + 4, 12, YELLOW);
}

static void LoadLevelData(
    int level,
    int map[MAP_ROWS][MAP_COLS],
    Collectible items[MAX_ITEMS],
    int *itemCount,
    int *itemsCollected,
    EnemyBug *bug,
    Rectangle *caterpillar,
    bool *caterpillarAlive,
    Crocodile crocs[NUM_CROCS],
    Rectangle *player,
    char levelName[32],
    char itemLabel[24],
    int *questionsNeeded
) {
    int lvl1Pattern[MAP_ROWS][MAP_COLS] = {
        { 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1 },
        { 1, 0, 0, 0, 0, 0, 0, 1, 1, 0, 0, 0, 3, 3, 3, 0, 0, 0, 0, 1 },
        { 1, 0, 4, 0, 1, 0, 0, 0, 0, 0, 0, 0, 3, 0, 3, 1, 0, 5, 0, 1 },
        { 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 4, 0, 3, 0, 3, 0, 0, 0, 0, 1 },
        { 1, 3, 3, 3, 3, 0, 0, 0, 0, 0, 0, 0, 3, 0, 3, 0, 0, 0, 0, 1 },
        { 1, 0, 0, 0, 3, 0, 0, 0, 5, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1 },
        { 1, 0, 0, 0, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 0, 0, 1 },
        { 1, 0, 5, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 3, 0, 5, 1 },
        { 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 4, 0, 0, 0, 0, 0, 3, 0, 0, 1 },
        { 1, 0, 4, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 3, 0, 1, 1 },
        { 1, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 4, 0, 0, 0, 3, 0, 0, 1 },
        { 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 3, 0, 0, 1 },
        { 1, 0, 5, 0, 0, 0, 0, 0, 0, 1, 1, 0, 0, 0, 0, 0, 3, 0, 0, 1 },
        { 1, 0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 0, 0, 0, 0, 0, 0, 0, 0, 1 },
        { 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1 }
    };

    int lvl2Pattern[MAP_ROWS][MAP_COLS] = {
        { 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1 },
        { 1, 3, 3, 3, 2, 2, 2, 4, 4, 4, 2, 2, 2, 3, 3, 3, 3, 3, 4, 1 },
        { 1, 3, 1, 3, 2, 0, 2, 4, 1, 4, 2, 0, 2, 3, 1, 1, 1, 3, 0, 1 },
        { 1, 3, 3, 3, 2, 2, 2, 4, 4, 4, 2, 2, 2, 3, 1, 4, 1, 3, 0, 1 },
        { 1, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 3, 1, 4, 1, 3, 0, 1 },
        { 1, 2, 1, 1, 1, 2, 1, 1, 5, 1, 1, 2, 1, 3, 1, 1, 1, 3, 0, 1 },
        { 1, 2, 1, 4, 1, 2, 1, 2, 2, 2, 1, 2, 1, 3, 3, 3, 3, 3, 0, 1 },
        { 1, 2, 1, 4, 1, 2, 1, 2, 5, 2, 1, 2, 1, 2, 2, 2, 2, 2, 0, 1 },
        { 1, 2, 1, 1, 1, 2, 1, 2, 2, 2, 1, 2, 1, 2, 0, 2, 2, 4, 4, 1 },
        { 1, 2, 2, 2, 2, 2, 1, 2, 0, 2, 1, 2, 1, 2, 2, 2, 2, 4, 1, 1 },
        { 1, 1, 1, 5, 1, 1, 1, 2, 2, 2, 1, 5, 1, 1, 1, 5, 1, 1, 1, 1 },
        { 1, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 1 },
        { 1, 2, 0, 2, 2, 2, 2, 4, 4, 4, 2, 2, 2, 2, 0, 2, 2, 2, 2, 1 },
        { 1, 2, 2, 2, 2, 2, 2, 4, 1, 4, 2, 2, 2, 2, 2, 2, 2, 0, 2, 1 },
        { 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1 }
    };

    int lvl3Pattern[MAP_ROWS][MAP_COLS] = {
        { 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1 },
        { 1, 4, 0, 0, 0, 0, 0, 4, 4, 4, 0, 0, 0, 0, 0, 0, 0, 4, 0, 1 },
        { 1, 0, 3, 0, 1, 0, 0, 4, 1, 4, 0, 0, 1, 0, 3, 0, 0, 0, 0, 1 },
        { 1, 0, 0, 0, 0, 0, 0, 4, 4, 4, 0, 0, 0, 0, 0, 0, 0, 0, 4, 1 },
        { 1, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1 },
        { 1, 0, 0, 0, 3, 0, 0, 0, 0, 0, 0, 0, 3, 0, 0, 0, 0, 4, 0, 1 },
        { 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1 },
        { 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1 },
        { 1, 0, 4, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1 },
        { 1, 0, 0, 0, 0, 0, 0, 0, 3, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 1 },
        { 1, 1, 1, 0, 1, 1, 1, 0, 0, 0, 1, 0, 1, 1, 1, 0, 1, 1, 1, 1 },
        { 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1 },
        { 1, 0, 3, 0, 0, 0, 0, 4, 4, 4, 0, 0, 0, 0, 3, 0, 0, 0, 0, 1 },
        { 1, 0, 0, 0, 0, 0, 0, 4, 1, 4, 0, 0, 0, 0, 0, 0, 0, 3, 0, 1 },
        { 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1 }
    };

    *itemsCollected = 0;
    *caterpillarAlive = false;

    if (level == 1)
    {
        player->x = 380.0f;
        player->y = 280.0f;
        for (int r = 0; r < MAP_ROWS; r++)
            for (int c = 0; c < MAP_COLS; c++)
                map[r][c] = lvl1Pattern[r][c];

        snprintf(levelName, 32, "Bloom Meadow");
        snprintf(itemLabel, 24, "Berries");
        *itemCount = 5;
        *questionsNeeded = 2;

        int cols[5] = { 2, 12, 5, 17, 10 };
        int rows[5] = { 2, 3, 9, 8, 12 };
        for (int i = 0; i < *itemCount; i++)
        {
            items[i].bounds = (Rectangle){ (float)(cols[i] * TILE_SIZE + 7), (float)(rows[i] * TILE_SIZE + 7), 26.0f, 26.0f };
            items[i].collected = false;
        }
        bug->bounds = (Rectangle){ (float)(14 * TILE_SIZE + 4), (float)(7 * TILE_SIZE + 4), 32.0f, 32.0f };
        bug->active = false;
        bug->hp = 1;
        bug->isBoss = false;
        bug->speed = 0.0f;
    }
    else if (level == 2)
    {
        player->x = 1.0f * TILE_SIZE + 3.0f;
        player->y = 1.0f * TILE_SIZE + 3.0f;
        for (int r = 0; r < MAP_ROWS; r++)
            for (int c = 0; c < MAP_COLS; c++)
                map[r][c] = lvl2Pattern[r][c];

        snprintf(levelName, 32, "Crystal Creek");
        snprintf(itemLabel, 24, "Crystals");
        *itemCount = 7;
        *questionsNeeded = 3;

        int cols[7] = { 3, 8, 13, 15, 3, 11, 18 };
        int rows[7] = { 1, 5, 1, 6, 10, 10, 2 };
        for (int i = 0; i < *itemCount; i++)
        {
            items[i].bounds = (Rectangle){ (float)(cols[i] * TILE_SIZE + 7), (float)(rows[i] * TILE_SIZE + 7), 26.0f, 26.0f };
            items[i].collected = false;
        }
        bug->bounds = (Rectangle){ (float)(17 * TILE_SIZE + 4), (float)(3 * TILE_SIZE + 4), 32.0f, 32.0f };
        bug->active = false;
        bug->hp = 1;
        bug->isBoss = false;
        bug->speed = 0.0f;

        crocs[0] = (Crocodile){ { 2.0f * TILE_SIZE + 4, 4.0f * TILE_SIZE + 10, 32.0f, 20.0f }, 1.0f, 0.0f, 85.0f };
        crocs[1] = (Crocodile){ { 14.0f * TILE_SIZE + 4, 7.0f * TILE_SIZE + 10, 32.0f, 20.0f }, 1.0f, 0.0f, 95.0f };
        crocs[2] = (Crocodile){ { 5.0f * TILE_SIZE + 4, 11.0f * TILE_SIZE + 10, 32.0f, 20.0f }, -1.0f, 0.0f, 105.0f };
    }
    else
    {
        player->x = 380.0f;
        player->y = 280.0f;
        for (int r = 0; r < MAP_ROWS; r++)
            for (int c = 0; c < MAP_COLS; c++)
                map[r][c] = lvl3Pattern[r][c];

        snprintf(levelName, 32, "Starry Hollow");
        snprintf(itemLabel, 24, "Stars");
        *itemCount = 10;
        *questionsNeeded = 5;

        int cols[10] = { 2, 6, 10, 14, 17, 3, 7, 12, 16, 9 };
        int rows[10] = { 2, 2, 2, 2, 4, 11, 12, 11, 12, 12 };
        for (int i = 0; i < *itemCount; i++)
        {
            items[i].bounds = (Rectangle){ (float)(cols[i] * TILE_SIZE + 7), (float)(rows[i] * TILE_SIZE + 7), 26.0f, 26.0f };
            items[i].collected = false;
        }

        *caterpillar = (Rectangle){ 2.0f * TILE_SIZE, 6.0f * TILE_SIZE, 34.0f, 34.0f };
        *caterpillarAlive = true;

        bug->bounds = (Rectangle){ (float)(15 * TILE_SIZE - 4), (float)(7 * TILE_SIZE - 4), 44.0f, 44.0f };
        bug->active = false;
        bug->hp = 1;
        bug->isBoss = true;
        bug->speed = 0.0f;
    }
}

static int FindPlayerLinear(
    char names[][NAME_LEN],
    int count,
    const char *targetName
) {
    if (targetName[0] == '\0') return -1;

    for (int i = 0; i < count; i++)
    {
        bool same = true;
        for (int k = 0; names[i][k] != '\0' || targetName[k] != '\0'; k++)
        {
            if (tolower((unsigned char)names[i][k]) != tolower((unsigned char)targetName[k]))
            {
                same = false;
                break;
            }
        }
        if (same) return i;
    }
    return -1;
}

static void SortLeaderboardBubble(
    char names[][NAME_LEN],
    int xp[],
    int levels[],
    int count,
    int *activeIndex
) {
    for (int pass = 0; pass < count - 1; pass++)
    {
        for (int i = 0; i < count - 1 - pass; i++)
        {
            if (xp[i] < xp[i + 1])
            {
                int tempXP = xp[i];
                xp[i] = xp[i + 1];
                xp[i + 1] = tempXP;

                int tempLevel = levels[i];
                levels[i] = levels[i + 1];
                levels[i + 1] = tempLevel;

                char tempName[NAME_LEN];
                strncpy(tempName, names[i], NAME_LEN);
                tempName[NAME_LEN - 1] = '\0';
                strncpy(names[i], names[i + 1], NAME_LEN);
                names[i][NAME_LEN - 1] = '\0';
                strncpy(names[i + 1], tempName, NAME_LEN);
                names[i + 1][NAME_LEN - 1] = '\0';

                if (activeIndex != NULL)
                {
                    if (*activeIndex == i) *activeIndex = i + 1;
                    else if (*activeIndex == i + 1) *activeIndex = i;
                }
            }
        }
    }
}

static void RegisterOrSelectPlayer(
    char names[][NAME_LEN],
    int xp[],
    int levels[],
    int *playerCount,
    int *activeIndex,
    const char *enteredName
) {
    char cleanName[NAME_LEN];
    if (enteredName[0] == '\0')
    {
        snprintf(cleanName, NAME_LEN, "Player");
    }
    else
    {
        snprintf(cleanName, NAME_LEN, "%s", enteredName);
    }

    int existing = FindPlayerLinear(names, *playerCount, cleanName);
    if (existing != -1)
    {
        *activeIndex = existing;
    }
    else if (*playerCount < MAX_PLAYERS)
    {
        int idx = *playerCount;
        snprintf(names[idx], NAME_LEN, "%s", cleanName);
        xp[idx] = 0;
        levels[idx] = 1;
        *activeIndex = idx;
        (*playerCount)++;
    }
    else
    {
        int idx = MAX_PLAYERS - 1;
        snprintf(names[idx], NAME_LEN, "%s", cleanName);
        xp[idx] = 0;
        levels[idx] = 1;
        *activeIndex = idx;
    }
}

int main(void)
{
    srand((unsigned int)time(NULL));

    InitWindow(SCREEN_WIDTH, SCREEN_HEIGHT, "CodeQuest");
    SetTargetFPS(60);

    Texture2D ninja = LoadTexture("assets/SpriteSheet.png");

    char playerNames[MAX_PLAYERS][NAME_LEN] = {
        "Ayaan",
        "Nadia",
        "Rohan",
        "", "", "", "", "", "", ""
    };
    int playerXP[MAX_PLAYERS] = { 120, 85, 60, 0, 0, 0, 0, 0, 0, 0 };
    int playerLevels[MAX_PLAYERS] = { 3, 2, 2, 1, 1, 1, 1, 1, 1, 1 };
    int playerCount = 3;
    int activeProfileIndex = 0;

    bool enteringName = true;
    bool showingHowToPlay = false;
    char nameInput[NAME_LEN] = "";

    int map[MAP_ROWS][MAP_COLS];
    Collectible items[MAX_ITEMS];
    Crocodile crocs[NUM_CROCS];
    int itemCount = 5;
    int itemsCollected = 0;
    int lives = 3;
    int xp = 0;
    int level = 1;
    int questionsNeeded = 2;
    int questionsAnsweredInBattle = 0;
    char levelName[32];
    char itemLabel[24];

    int crocDamageBuffer = 0;
    int caterpillarDamageBuffer = 0;
    float hurtCooldown = 0.0f;

    Rectangle player = { 380.0f, 280.0f, 34.0f, 34.0f };
    float speed = 200.0f;

    Rectangle caterpillar = { 0 };
    bool caterpillarAlive = false;
    float caterpillarSpeed = 95.0f;

    bool isJumping = false;
    float jumpTimer = 0.0f;
    float jumpDuration = 0.34f;
    float jumpCooldown = 0.0f;
    float jumpHeightOffset = 0.0f;

    EnemyBug bug = { 0 };

    // Beginner-friendly C programming questions
    QuizQuestion questions[NUM_QUESTIONS] = {
        {
            "What index does a C array start at?",
            { "1) -1", "2) 0", "3) 1", "4) 10" },
            1,
            "Hint: In C, the very first item in an array is at position 0."
        },
        {
            "Which operator gives the remainder after division?",
            { "1) /", "2) *", "3) %", "4) +" },
            2,
            "Hint: For example, 5 % 2 leaves a remainder of 1."
        },
        {
            "Which loop always runs at least once?",
            { "1) for", "2) while", "3) do-while", "4) switch" },
            2,
            "Hint: It runs the code block first, then checks the condition at the end."
        },
        {
            "Which format specifier prints an integer in printf?",
            { "1) %f", "2) %c", "3) %s", "4) %d" },
            3,
            "Hint: 'd' stands for decimal whole number."
        },
        {
            "Which header file is needed for printf and scanf?",
            { "1) <stdio.h>", "2) <math.h>", "3) <string.h>", "4) <ctype.h>" },
            0,
            "Hint: It stands for standard input/output."
        },
        {
            "What symbol ends most statements in C?",
            { "1) :", "2) ;", "3) .", "4) ," },
            1,
            "Hint: A semicolon looks like a dot above a comma."
        },
        {
            "Which keyword stops a loop right away?",
            { "1) stop", "2) exit", "3) break", "4) next" },
            2,
            "Hint: It 'breaks' out of the loop early."
        },
        {
            "What character marks the end of a C string?",
            { "1) '\\n'", "2) '\\t'", "3) '\\0'", "4) ' '" },
            2,
            "Hint: Every C text string ends with the null character '\\0'."
        },
        {
            "Which function prints text to the screen in C?",
            { "1) scan()", "2) printf()", "3) read()", "4) show()" },
            1,
            "Hint: 'print' + 'f' (formatted)."
        },
        {
            "Which function reads user input from the keyboard?",
            { "1) scanf()", "2) print()", "3) write()", "4) out()" },
            0,
            "Hint: 'scan' + 'f' (formatted)."
        },
        {
            "Which data type stores a whole number like 25?",
            { "1) float", "2) char", "3) int", "4) double" },
            2,
            "Hint: Short for integer."
        },
        {
            "Which data type stores a single letter like 'A'?",
            { "1) int", "2) char", "3) float", "4) bool" },
            1,
            "Hint: Short for character."
        },
        {
            "Which format specifier prints a decimal (float) number?",
            { "1) %d", "2) %c", "3) %f", "4) %s" },
            2,
            "Hint: 'f' stands for float."
        },
        {
            "Which format specifier prints a string of text?",
            { "1) %s", "2) %d", "3) %f", "4) %c" },
            0,
            "Hint: 's' stands for string."
        },
        {
            "What does x++ do to a variable x?",
            { "1) Subtracts 1 from x", "2) Adds 1 to x", "3) Multiplies x by 2", "4) Sets x to 0" },
            1,
            "Hint: The '++' operator increases the value by 1."
        },
        {
            "Which symbol is used to check if two values are equal?",
            { "1) =", "2) ==", "3) !=", "4) <=" },
            1,
            "Hint: Single '=' assigns a value; double '==' compares equality."
        },
        {
            "What does '!=' mean in an if condition?",
            { "1) Equal to", "2) Not equal to", "3) Greater than", "4) Less than" },
            1,
            "Hint: '!' means NOT, so '!=' means not equal."
        },
        {
            "Which operator means logical AND in C?",
            { "1) &", "2) &&", "3) ||", "4) !" },
            1,
            "Hint: Both conditions must be true when using this double symbol."
        },
        {
            "Which operator means logical OR in C?",
            { "1) |", "2) &&", "3) ||", "4) !" },
            2,
            "Hint: At least one condition needs to be true with two pipes."
        },
        {
            "Which keyword runs code only when a condition is true?",
            { "1) for", "2) if", "3) return", "4) switch" },
            1,
            "Hint: It's a two-letter word used for basic decisions."
        },
        {
            "Which keyword runs when an 'if' condition is false?",
            { "1) else", "2) then", "3) case", "4) main" },
            0,
            "Hint: Pairs right after an if block as the fallback branch."
        },
        {
            "Which braces group a block of code together in C?",
            { "1) ( )", "2) [ ]", "3) { }", "4) < >" },
            2,
            "Hint: Curly braces wrap functions, loops, and if blocks."
        },
        {
            "Which brackets are used for array indexes like arr[0]?",
            { "1) { }", "2) [ ]", "3) ( )", "4) \" \"" },
            1,
            "Hint: Square brackets hold the index number."
        },
        {
            "Which header lets you use true and false in C?",
            { "1) <stdbool.h>", "2) <stdio.h>", "3) <math.h>", "4) <string.h>" },
            0,
            "Hint: 'bool' stands for boolean (true/false)."
        },
        {
            "What does '\\n' do inside printf?",
            { "1) Prints a tab", "2) Starts a new line", "3) Clears the screen", "4) Ends the program" },
            1,
            "Hint: 'n' stands for newline."
        },
        {
            "Which function in main() usually returns 0 when finished?",
            { "1) start()", "2) main()", "3) loop()", "4) draw()" },
            1,
            "Hint: Every C program starts running at this function."
        }
    };

    ShuffleQuestions(questions, NUM_QUESTIONS);
    LoadLevelData(level, map, items, &itemCount, &itemsCollected, &bug, &caterpillar, &caterpillarAlive, crocs, &player, levelName, itemLabel, &questionsNeeded);

    int currentQuestion = 0;

    bool battleTriggered = false;
    bool bugDefeated = false;
    bool hintVisible = false;
    bool victory = false;
    bool scoreRecorded = false;
    bool showLeaderboard = false;

    char searchQuery[NAME_LEN] = "Ayaan";
    char searchStatus[96] = "Type a name, press ENTER to Linear Search, or ESC to close.";
    char feedbackText[128] = "Press 1, 2, 3, or 4 to answer! (H for hint)";
    char hazardAlert[96] = "";
    float hazardAlertTimer = 0.0f;

    Rectangle frame = { 0.0f, 0.0f, 32.0f, 32.0f };
    int dirCol = 0;
    int walkStep = 0;
    float animTimer = 0.0f;
    float frameSpeed = 0.14f;
    float elapsedTime = 0.0f;

    while (!WindowShouldClose())
    {
        float deltaTime = GetFrameTime();
        elapsedTime += deltaTime;
        bool moving = false;

        if (hurtCooldown > 0.0f) hurtCooldown -= deltaTime;
        if (hazardAlertTimer > 0.0f) hazardAlertTimer -= deltaTime;

        float dx = 0.0f;
        float dy = 0.0f;

        bool gameOver = (lives <= 0);

        if (enteringName)
        {
            int key = GetCharPressed();
            while (key > 0)
            {
                int len = (int)strlen(nameInput);
                if (key >= 32 && key <= 126 && len < NAME_LEN - 1)
                {
                    nameInput[len] = (char)key;
                    nameInput[len + 1] = '\0';
                }
                key = GetCharPressed();
            }

            if (IsKeyPressed(KEY_BACKSPACE))
            {
                int len = (int)strlen(nameInput);
                if (len > 0) nameInput[len - 1] = '\0';
            }

            if (IsKeyPressed(KEY_ENTER))
            {
                RegisterOrSelectPlayer(playerNames, playerXP, playerLevels, &playerCount, &activeProfileIndex, nameInput);
                snprintf(searchQuery, NAME_LEN, "%s", playerNames[activeProfileIndex]);
                ShuffleQuestions(questions, NUM_QUESTIONS);
                currentQuestion = 0;
                enteringName = false;
                showingHowToPlay = true;
            }
        }
        else if (showingHowToPlay)
        {
            if (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_S) || IsKeyPressed(KEY_SPACE))
            {
                showingHowToPlay = false;
            }
        }
        else
        {
            if ((gameOver || victory) && !scoreRecorded)
            {
                if (xp > playerXP[activeProfileIndex]) playerXP[activeProfileIndex] = xp;
                if (level > playerLevels[activeProfileIndex]) playerLevels[activeProfileIndex] = level;
                SortLeaderboardBubble(playerNames, playerXP, playerLevels, playerCount, &activeProfileIndex);
                scoreRecorded = true;
            }

            if ((gameOver || victory) && !showLeaderboard)
            {
                if (IsKeyPressed(KEY_R))
                {
                    if (victory)
                    {
                        // Completed all 3 levels: restart from Level 1
                        level = 1;
                        xp = 0;
                    }
                    else
                    {
                        // Lost on current level: retry the current level
                        crocDamageBuffer = 0;
                        caterpillarDamageBuffer = 0;
                    }

                    lives = 3;
                    hurtCooldown = 0.0f;
                    victory = false;
                    battleTriggered = false;
                    bugDefeated = false;
                    hintVisible = false;
                    scoreRecorded = false;
                    isJumping = false;
                    jumpTimer = 0.0f;
                    jumpCooldown = 0.0f;
                    jumpHeightOffset = 0.0f;
                    LoadLevelData(level, map, items, &itemCount, &itemsCollected, &bug, &caterpillar, &caterpillarAlive, crocs, &player, levelName, itemLabel, &questionsNeeded);
                }
                else if (IsKeyPressed(KEY_N))
                {
                    lives = 3;
                    xp = 0;
                    level = 1;
                    ShuffleQuestions(questions, NUM_QUESTIONS);
                    currentQuestion = 0;
                    crocDamageBuffer = 0;
                    caterpillarDamageBuffer = 0;
                    hurtCooldown = 0.0f;
                    victory = false;
                    battleTriggered = false;
                    bugDefeated = false;
                    hintVisible = false;
                    scoreRecorded = false;
                    isJumping = false;
                    jumpTimer = 0.0f;
                    jumpCooldown = 0.0f;
                    jumpHeightOffset = 0.0f;
                    nameInput[0] = '\0';
                    showingHowToPlay = false;
                    enteringName = true;
                    LoadLevelData(level, map, items, &itemCount, &itemsCollected, &bug, &caterpillar, &caterpillarAlive, crocs, &player, levelName, itemLabel, &questionsNeeded);
                }
            }

            if (!battleTriggered && (IsKeyPressed(KEY_TAB) || ((gameOver || victory) && IsKeyPressed(KEY_L))))
            {
                showLeaderboard = !showLeaderboard;
                if (showLeaderboard)
                {
                    if (xp > playerXP[activeProfileIndex]) playerXP[activeProfileIndex] = xp;
                    if (level > playerLevels[activeProfileIndex]) playerLevels[activeProfileIndex] = level;
                    SortLeaderboardBubble(playerNames, playerXP, playerLevels, playerCount, &activeProfileIndex);
                }
            }

            if (showLeaderboard)
            {
                int key = GetCharPressed();
                while (key > 0)
                {
                    int len = (int)strlen(searchQuery);
                    if (key >= 32 && key <= 126 && len < NAME_LEN - 1)
                    {
                        searchQuery[len] = (char)key;
                        searchQuery[len + 1] = '\0';
                    }
                    key = GetCharPressed();
                }

                if (IsKeyPressed(KEY_BACKSPACE))
                {
                    int len = (int)strlen(searchQuery);
                    if (len > 0) searchQuery[len - 1] = '\0';
                }

                if (IsKeyPressed(KEY_ENTER))
                {
                    int foundIdx = FindPlayerLinear(playerNames, playerCount, searchQuery);
                    if (foundIdx != -1)
                    {
                        snprintf(searchStatus, sizeof(searchStatus),
                                 "Found '%s': %d HP, Level %d",
                                 playerNames[foundIdx], playerXP[foundIdx], playerLevels[foundIdx]);
                    }
                    else
                    {
                        snprintf(searchStatus, sizeof(searchStatus),
                                 "Player '%s' not found (Linear Search).", searchQuery);
                    }
                }

                if (IsKeyPressed(KEY_ESCAPE))
                {
                    showLeaderboard = false;
                }
            }
            else if (!battleTriggered && !gameOver && !victory)
            {
                if (jumpCooldown > 0.0f) jumpCooldown -= deltaTime;

                if (!isJumping && jumpCooldown <= 0.0f &&
                    (IsKeyPressed(KEY_SPACE) || IsKeyPressed(KEY_LEFT_SHIFT) || IsKeyPressed(KEY_RIGHT_SHIFT)))
                {
                    isJumping = true;
                    jumpTimer = 0.0f;
                    jumpCooldown = 0.65f;
                }

                if (isJumping)
                {
                    jumpTimer += deltaTime;
                    float progress = jumpTimer / jumpDuration;
                    if (progress >= 1.0f)
                    {
                        isJumping = false;
                        jumpTimer = 0.0f;
                        jumpHeightOffset = 0.0f;

                        if (HitsObstacle(player, map))
                        {
                            player.y -= 16.0f;
                        }
                    }
                    else
                    {
                        jumpHeightOffset = sinf(progress * PI) * 20.0f;
                    }
                }

                bool inWater = (!isJumping && IsPlayerInWater(level, player, map));
                float moveSpeed = isJumping ? (speed * 1.25f) : (inWater ? (speed * 0.72f) : speed);

                if (IsKeyDown(KEY_DOWN) || IsKeyDown(KEY_S))
                {
                    dy += moveSpeed * deltaTime;
                    dirCol = 0;
                    moving = true;
                }
                if (IsKeyDown(KEY_UP) || IsKeyDown(KEY_W))
                {
                    dy -= moveSpeed * deltaTime;
                    dirCol = 1;
                    moving = true;
                }
                if (IsKeyDown(KEY_LEFT) || IsKeyDown(KEY_A))
                {
                    dx -= moveSpeed * deltaTime;
                    dirCol = 2;
                    moving = true;
                }
                if (IsKeyDown(KEY_RIGHT) || IsKeyDown(KEY_D))
                {
                    dx += moveSpeed * deltaTime;
                    dirCol = 3;
                    moving = true;
                }

                player.x += dx;
                if (player.x < 0.0f) player.x = 0.0f;
                if (player.x + player.width > SCREEN_WIDTH) player.x = SCREEN_WIDTH - player.width;
                if (!isJumping && HitsObstacle(player, map))
                {
                    player.x -= dx;
                }

                player.y += dy;
                if (player.y < 0.0f) player.y = 0.0f;
                if (player.y + player.height > SCREEN_HEIGHT) player.y = SCREEN_HEIGHT - player.height;
                if (!isJumping && HitsObstacle(player, map))
                {
                    player.y -= dy;
                }

                if (level == 2)
                {
                    for (int i = 0; i < NUM_CROCS; i++)
                    {
                        float nextX = crocs[i].bounds.x + crocs[i].dirX * crocs[i].speed * deltaTime;
                        Rectangle testBox = crocs[i].bounds;
                        testBox.x = nextX;

                        int checkCol = (int)((nextX + (crocs[i].dirX > 0 ? crocs[i].bounds.width : 0)) / TILE_SIZE);
                        int checkRow = (int)((crocs[i].bounds.y + crocs[i].bounds.height / 2.0f) / TILE_SIZE);

                        if (checkCol <= 0 || checkCol >= MAP_COLS - 1 ||
                            HitsObstacle(testBox, map) ||
                            map[checkRow][checkCol] != 2)
                        {
                            crocs[i].dirX *= -1.0f;
                        }
                        else
                        {
                            crocs[i].bounds.x = nextX;
                        }

                        if (!isJumping && hurtCooldown <= 0.0f && CheckCollisionRecs(player, crocs[i].bounds))
                        {
                            hurtCooldown = 1.1f;
                            xp -= 15;
                            if (xp < 0) xp = 0;
                            crocDamageBuffer += 15;

                            if (crocDamageBuffer >= 45)
                            {
                                crocDamageBuffer -= 45;
                                lives--;
                                if (lives < 0) lives = 0;
                                snprintf(hazardAlert, sizeof(hazardAlert), "Crocodile bite! -15 HP (45 dmg = -1 Heart!)");
                            }
                            else
                            {
                                snprintf(hazardAlert, sizeof(hazardAlert), "Crocodile bite! -15 HP (%d/45 toward Heart loss)", crocDamageBuffer);
                            }
                            hazardAlertTimer = 2.2f;
                        }
                    }
                }

                for (int i = 0; i < itemCount; i++)
                {
                    if (!items[i].collected && CheckCollisionRecs(player, items[i].bounds))
                    {
                        items[i].collected = true;
                        itemsCollected++;
                        xp += 10;
                    }
                }

                if (level == 3)
                {
                    if (caterpillarAlive && itemsCollected < itemCount)
                    {
                        float toPlayerX = player.x - caterpillar.x;
                        float toPlayerY = player.y - caterpillar.y;
                        float dist = sqrtf(toPlayerX * toPlayerX + toPlayerY * toPlayerY);

                        if (dist > 1.0f)
                        {
                            float stepX = (toPlayerX / dist) * caterpillarSpeed * deltaTime;
                            float stepY = (toPlayerY / dist) * caterpillarSpeed * deltaTime;

                            caterpillar.x += stepX;
                            if (HitsObstacle(caterpillar, map)) caterpillar.x -= stepX;

                            caterpillar.y += stepY;
                            if (HitsObstacle(caterpillar, map)) caterpillar.y -= stepY;
                        }

                        if (!isJumping && hurtCooldown <= 0.0f && CheckCollisionRecs(player, caterpillar))
                        {
                            hurtCooldown = 1.15f;
                            xp -= 25;
                            if (xp < 0) xp = 0;
                            caterpillarDamageBuffer += 25;

                            if (caterpillarDamageBuffer >= 50)
                            {
                                caterpillarDamageBuffer -= 50;
                                lives--;
                                if (lives < 0) lives = 0;
                                snprintf(hazardAlert, sizeof(hazardAlert), "Caterpillar hit! -25 HP (50 dmg = -1 Heart!)");
                            }
                            else
                            {
                                snprintf(hazardAlert, sizeof(hazardAlert), "Caterpillar hit! -25 HP (%d/50 toward Heart loss)", caterpillarDamageBuffer);
                            }
                            hazardAlertTimer = 2.2f;
                        }
                    }
                    else if (itemsCollected >= itemCount && caterpillarAlive)
                    {
                        caterpillarAlive = false;
                        bug.active = true;
                        snprintf(hazardAlert, sizeof(hazardAlert), "Caterpillar defeated! BIG BOSS BUG appeared!");
                        hazardAlertTimer = 2.6f;
                    }
                }
                else
                {
                    if (itemsCollected >= itemCount && !bug.active && bug.hp > 0)
                    {
                        bug.active = true;
                    }
                }

                if (!isJumping && bug.active && CheckCollisionRecs(player, bug.bounds))
                {
                    battleTriggered = true;
                    bugDefeated = false;
                    hintVisible = false;
                    questionsAnsweredInBattle = 0;
                    snprintf(feedbackText, sizeof(feedbackText),
                             "Question 1/%d: Press 1-4 to answer (H for hint)!", questionsNeeded);
                }
            }
            else if (battleTriggered && !gameOver && !victory)
            {
                if (!bugDefeated && IsKeyPressed(KEY_H))
                {
                    hintVisible = true;
                }

                int chosen = -1;
                if (IsKeyPressed(KEY_ONE) || IsKeyPressed(KEY_KP_1) || IsKeyPressed(KEY_A)) chosen = 0;
                if (IsKeyPressed(KEY_TWO) || IsKeyPressed(KEY_KP_2) || IsKeyPressed(KEY_B)) chosen = 1;
                if (IsKeyPressed(KEY_THREE) || IsKeyPressed(KEY_KP_3) || IsKeyPressed(KEY_C)) chosen = 2;
                if (IsKeyPressed(KEY_FOUR) || IsKeyPressed(KEY_KP_4) || IsKeyPressed(KEY_D)) chosen = 3;

                if (!bugDefeated && chosen != -1)
                {
                    if (chosen == questions[currentQuestion].correctIndex)
                    {
                        questionsAnsweredInBattle++;
                        xp += bug.isBoss ? 25 : 20;
                        currentQuestion = (currentQuestion + 1) % NUM_QUESTIONS;
                        hintVisible = false;

                        if (questionsAnsweredInBattle >= questionsNeeded)
                        {
                            bug.active = false;
                            bug.hp = 0;

                            if (level == TOTAL_LEVELS)
                            {
                                battleTriggered = false;
                                bugDefeated = false;
                                victory = true;
                            }
                            else
                            {
                                bugDefeated = true;
                                snprintf(feedbackText, sizeof(feedbackText),
                                         "All %d questions solved! Press ENTER for Level %d!",
                                         questionsNeeded, level + 1);
                            }
                        }
                        else
                        {
                            snprintf(feedbackText, sizeof(feedbackText),
                                     "Correct! Question %d/%d — Press 1-4 (H for hint)!",
                                     questionsAnsweredInBattle + 1, questionsNeeded);
                        }
                    }
                    else
                    {
                        lives--;
                        if (lives <= 0)
                        {
                            lives = 0;
                            snprintf(feedbackText, sizeof(feedbackText), "Wrong answer! Out of hearts!");
                        }
                        else
                        {
                            snprintf(feedbackText, sizeof(feedbackText),
                                     "Wrong! Lost 1 heart. Retry Question %d/%d (H for hint)!",
                                     questionsAnsweredInBattle + 1, questionsNeeded);
                        }
                    }
                }

                if (bugDefeated && IsKeyPressed(KEY_ENTER))
                {
                    battleTriggered = false;
                    bugDefeated = false;
                    hintVisible = false;

                    if (level < TOTAL_LEVELS)
                    {
                        level++;
                        LoadLevelData(level, map, items, &itemCount, &itemsCollected, &bug, &caterpillar, &caterpillarAlive, crocs, &player, levelName, itemLabel, &questionsNeeded);
                    }
                }
            }
        }

        if (moving)
        {
            animTimer += deltaTime;
            if (animTimer >= frameSpeed)
            {
                animTimer = 0.0f;
                walkStep = (walkStep + 1) % 2;
            }
        }
        else
        {
            walkStep = 0;
            animTimer = 0.0f;
        }

        frame.x = (float)(dirCol * 32);
        frame.y = (float)(walkStep * 32);

        BeginDrawing();

        if (enteringName || showingHowToPlay)
        {
            DrawNightWelcomeBackground(elapsedTime);
        }
        else
        {
            DrawWorldMap(level, map, elapsedTime);
            if (level == 2)
            {
                DrawCrocodiles(crocs, NUM_CROCS, elapsedTime);
            }
            DrawCollectibles(level, items, itemCount, elapsedTime);
            if (level == 3 && caterpillarAlive)
            {
                DrawCaterpillar(caterpillar, elapsedTime);
            }
            DrawCodingBug(bug);

            bool swimming = (!isJumping && IsPlayerInWater(level, player, map));
            Color ninjaTint = (hurtCooldown > 0.0f && ((int)(elapsedTime * 14.0f) % 2 == 0))
                                ? (Color){ 255, 130, 130, 220 }
                                : WHITE;

            if (swimming)
            {
                float bobSwim = sinf(elapsedTime * 7.0f) * 2.0f;
                Rectangle upperFrame = { frame.x, frame.y, 32.0f, 19.0f };
                Rectangle swimDrawRect = {
                    player.x - 15.0f,
                    player.y - 4.0f + bobSwim,
                    64.0f,
                    38.0f
                };
                DrawTexturePro(ninja, upperFrame, swimDrawRect, (Vector2){ 0.0f, 0.0f }, 0.0f, ninjaTint);

                int pCx = (int)(player.x + player.width / 2.0f);
                int pCy = (int)(player.y + player.height - 6.0f);
                float stroke = sinf(elapsedTime * 10.0f) * 6.0f;
                DrawLine(pCx - 16, pCy - 4 + (int)stroke, pCx - 8, pCy - 2, (Color){ 55, 75, 65, 255 });
                DrawLine(pCx + 16, pCy - 4 - (int)stroke, pCx + 8, pCy - 2, (Color){ 55, 75, 65, 255 });
                DrawEllipseLines(pCx, pCy, 18.0f + sinf(elapsedTime * 6.0f) * 2.0f, 6.0f, RAYWHITE);
            }
            else
            {
                float shadowRadiusX = isJumping ? 11.0f : 16.0f;
                float shadowRadiusY = isJumping ? 4.0f : 6.0f;
                DrawEllipse((int)(player.x + player.width / 2.0f),
                            (int)(player.y + player.height - 2.0f),
                            shadowRadiusX, shadowRadiusY, (Color){ 0, 0, 0, 75 });

                float jumpScale = isJumping ? 1.12f : 1.0f;
                Rectangle drawRect = {
                    player.x - 15.0f,
                    player.y - 15.0f - jumpHeightOffset,
                    64.0f * jumpScale,
                    64.0f * jumpScale
                };
                DrawTexturePro(ninja, frame, drawRect, (Vector2){ 0.0f, 0.0f }, 0.0f, ninjaTint);
            }
        }

        DrawRectangle(0, 0, SCREEN_WIDTH, 80, (Color){ 25, 30, 42, 180 });
        DrawText("CODEQUEST", 20, 14, 30, GOLD);
        DrawText(enteringName ? "Night Prelude" : (showingHowToPlay ? "Guide" : levelName), 20, 48, 18, LIGHTGRAY);

        if (!enteringName && !showingHowToPlay)
        {
            DrawText("WASD/Arrows: Move  |  SPACE/SHIFT: Jump  |  TAB: Leaderboard", 20, 560, 19, WHITE);

            char hudText[144];
            snprintf(hudText, sizeof(hudText), "%s | LV %d | Hearts: %d | HP: %d | %s: %d/%d",
                     playerNames[activeProfileIndex], level, lives, xp, itemLabel, itemsCollected, itemCount);
            DrawText(hudText, 225, 20, 19, WHITE);

            if (hazardAlertTimer > 0.0f)
            {
                DrawText(hazardAlert, 225, 48, 17, ORANGE);
            }
        }

        if (enteringName)
        {
            DrawRectangle(130, 155, 540, 270, (Color){ 18, 24, 40, 235 });
            DrawRectangleLines(130, 155, 540, 270, GOLD);
            DrawText("WELCOME TO CODEQUEST", 225, 182, 28, GOLD);
            DrawText("Enter your adventurer name:", 235, 232, 22, WHITE);

            DrawRectangle(220, 272, 360, 38, (Color){ 38, 46, 70, 255 });
            DrawRectangleLines(220, 272, 360, 38, SKYBLUE);
            DrawText(nameInput[0] != '\0' ? nameInput : "Type name...", 232, 280, 22,
                     nameInput[0] != '\0' ? YELLOW : GRAY);

            DrawText("Press ENTER to continue", 268, 338, 20, GREEN);
            DrawText("(Existing names load via Linear Search)", 215, 375, 18, LIGHTGRAY);
        }
        else if (showingHowToPlay)
        {
            DrawRectangle(95, 95, 610, 415, (Color){ 16, 22, 38, 245 });
            DrawRectangleLines(95, 95, 610, 415, GOLD);

            DrawText("HOW TO PLAY CODEQUEST", 230, 115, 28, GOLD);
            DrawText("Your adventure begins!", 125, 152, 21, SKYBLUE);
            DrawText("Explore each area, collect items, and defeat bugs with C quiz answers.", 125, 180, 18, LIGHTGRAY);

            DrawText("- WASD / Arrow Keys: Move", 125, 218, 20, WHITE);
            DrawText("- Space / Shift: Jump over obstacles", 125, 248, 20, WHITE);
            DrawText("- Collect: Gather all items in each level", 125, 278, 20, WHITE);
            DrawText("- Quiz battles: Answer C questions to defeat bugs & bosses", 125, 308, 20, WHITE);
            DrawText("- Need help? Press H during battles for an optional hint!", 125, 338, 20, GREEN);

            DrawText("Press ENTER or S to skip & start!", 230, 445, 21, YELLOW);
        }
        else if (showLeaderboard)
        {
            DrawRectangle(90, 70, 620, 460, (Color){ 18, 22, 36, 248 });
            DrawRectangleLines(90, 70, 620, 460, SKYBLUE);
            DrawText("LEADERBOARD (BUBBLE SORT) & LINEAR SEARCH", 115, 90, 22, GOLD);

            int maxShown = playerCount < 6 ? playerCount : 6;
            for (int i = 0; i < maxShown; i++)
            {
                char rowText[96];
                snprintf(rowText, sizeof(rowText), "#%d  %-16s  HP: %3d   LV: %d",
                         i + 1, playerNames[i], playerXP[i], playerLevels[i]);
                DrawText(rowText, 120, 130 + i * 26, 20,
                         (i == activeProfileIndex) ? YELLOW : WHITE);
            }

            DrawText("Search Name:", 120, 315, 20, SKYBLUE);
            DrawRectangle(255, 310, 240, 30, (Color){ 40, 48, 70, 255 });
            DrawRectangleLines(255, 310, 240, 30, WHITE);
            DrawText(searchQuery, 265, 315, 20, YELLOW);
            DrawText("[ENTER]", 510, 315, 20, GREEN);

            DrawText(searchStatus, 120, 360, 19, LIGHTGRAY);
            DrawText("Press ESC or TAB to close", 120, 485, 18, GRAY);
        }
        else if (victory)
        {
            DrawRectangle(125, 155, 550, 285, (Color){ 15, 35, 25, 245 });
            DrawRectangleLines(125, 155, 550, 285, GOLD);
            DrawText("VICTORY!", 320, 180, 38, GOLD);
            char winTitle[80];
            snprintf(winTitle, sizeof(winTitle), "Well done, %s! All 3 levels cleared!", playerNames[activeProfileIndex]);
            DrawText(winTitle, 175, 232, 21, WHITE);
            char winStats[80];
            snprintf(winStats, sizeof(winStats), "Final HP: %d  |  Hearts Left: %d", xp, lives);
            DrawText(winStats, 250, 272, 22, GREEN);
            DrawText("Press R to Restart Level 1  |  N for New Player", 180, 330, 20, YELLOW);
            DrawText("Press L to view Leaderboard & Search", 220, 370, 20, SKYBLUE);
        }
        else if (gameOver)
        {
            DrawRectangle(135, 165, 530, 270, (Color){ 35, 15, 20, 242 });
            DrawRectangleLines(135, 165, 530, 270, RED);
            DrawText("GAME OVER", 295, 188, 36, RED);
            DrawText("All hearts lost to the coding bug!", 215, 238, 22, WHITE);
            char finalStats[64];
            snprintf(finalStats, sizeof(finalStats), "Final HP: %d  |  Level: %d", xp, level);
            DrawText(finalStats, 265, 275, 22, YELLOW);
            DrawText("Press R to Retry Level  |  N for New Player", 195, 330, 20, GREEN);
            DrawText("Press L to view Leaderboard & Search", 220, 368, 20, SKYBLUE);
        }
        else if (itemsCollected >= itemCount && !battleTriggered)
        {
            DrawText(bug.isBoss ? "Caterpillar defeated! Step onto the BIG BOSS BUG!"
                              : "All items collected! Walk into the BUG!", 165, 530, 20, YELLOW);
        }
        else if (battleTriggered)
        {
            DrawRectangle(80, 100, 640, 390, (Color){ 20, 24, 38, 246 });
            DrawRectangleLines(80, 100, 640, 390, WHITE);

            if (bugDefeated)
            {
                DrawText("LEVEL CLEARED!", 275, 185, 32, GOLD);
                DrawText(feedbackText, 125, 255, 22, GREEN);
            }
            else
            {
                QuizQuestion q = questions[currentQuestion];
                char battleHeader[64];
                snprintf(battleHeader, sizeof(battleHeader),
                         bug.isBoss ? "FINAL BOSS BATTLE (%d/%d)" : "BUG BATTLE (%d/%d)",
                         questionsAnsweredInBattle + 1 <= questionsNeeded ? questionsAnsweredInBattle + 1 : questionsNeeded,
                         questionsNeeded);
                DrawText(battleHeader, 110, 118, 26, YELLOW);
                DrawText(q.prompt, 110, 156, 22, WHITE);

                for (int c = 0; c < NUM_CHOICES; c++)
                {
                    DrawText(q.choices[c], 130, 194 + c * 30, 20, SKYBLUE);
                }

                if (!hintVisible)
                {
                    DrawText("Press H for a hint!", 110, 322, 19, GOLD);
                }
                else
                {
                    DrawText("HINT:", 110, 320, 18, GOLD);
                    DrawText(q.hint, 110, 342, 17, RAYWHITE);
                }

                DrawText(feedbackText, 110, 442, 19, ORANGE);
            }
        }

        EndDrawing();
    }

    UnloadTexture(ninja);
    CloseWindow();

    return 0;
}