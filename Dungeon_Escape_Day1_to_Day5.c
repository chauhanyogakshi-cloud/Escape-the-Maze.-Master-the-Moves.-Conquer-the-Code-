#include "raylib.h"
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <math.h>

// ============================================================
// DAY 1 - SECTION 1: CONSTANTS AND GAME SETTINGS
// ============================================================
#define ROWS 15
#define COLS 21
#define TILE 40
#define TOTAL_COINS 5
#define PANEL_WIDTH 260
#define SCREEN_WIDTH (COLS * TILE + PANEL_WIDTH)
#define SCREEN_HEIGHT (ROWS * TILE)
#define STACK_SIZE 500
#define MAX_HEALTH 3

// Map: 0 = floor, 1 = wall

// ============================================================
// DAY 1 + DAY 2 - SECTION 2: GLOBAL VARIABLES
// ============================================================
int map[ROWS][COLS];

Vector2 player;
float playerSpeed = 180.0f;
float playerRadius = 12.0f;

int keyX = -1, keyY = -1;
int hasKey = 0;

int exitX = COLS - 2;
int exitY = ROWS - 2;

int coinX[TOTAL_COINS];
int coinY[TOTAL_COINS];
int coinCollected[TOTAL_COINS] = {0};

int score = 0;
int gameWon = 0;

// Day 5 sound variables (declared here so earlier functions can use them)
Sound coinSound, keySound, hitSound, winSound;
int audioReady = 0;

// ============================================================
// DAY 2 - SECTION 3: LINKED LIST INVENTORY
// ============================================================
typedef struct Item
{
    char name[30];
    struct Item *next;
} Item;

Item *inventory = NULL;

// DAY 2 - SECTION 3.1: Add item to inventory
void AddItem(const char itemName[])
{
    Item *newItem = (Item *)malloc(sizeof(Item));
    if (newItem == NULL) return;

    strcpy(newItem->name, itemName);

    // Insert new node at the beginning
    newItem->next = inventory;
    inventory = newItem;
}

// DAY 2 - SECTION 3.2: Display inventory
void DrawInventory(void)
{
    Item *temp = inventory;
    int y = 150;

    DrawText("INVENTORY", COLS * TILE + 20, 125, 20, YELLOW);

    while (temp != NULL)
    {
        DrawText(temp->name, COLS * TILE + 20, y, 17, WHITE);
        y += 25;
        temp = temp->next;
    }
}

// DAY 2 - SECTION 3.3: Free linked-list memory
void FreeInventory(void)
{
    Item *temp;
    while (inventory != NULL)
    {
        temp = inventory;
        inventory = inventory->next;
        free(temp);
    }
}

// ============================================================
// DAY 1 - SECTION 4: RECURSIVE MAZE GENERATION
// ============================================================

// DAY 1 - SECTION 4.1: Shuffle directions
void ShuffleDirections(int directions[])
{
    for (int i = 3; i > 0; i--)
    {
        int j = GetRandomValue(0, i);
        int temp = directions[i];
        directions[i] = directions[j];
        directions[j] = temp;
    }
}

// DAY 1 - SECTION 4.2: Generate maze using recursion
void GenerateMaze(int x, int y)
{
    map[y][x] = 0;

    // 0 = Up, 1 = Down, 2 = Left, 3 = Right
    int dx[4] = {0, 0, -2, 2};
    int dy[4] = {-2, 2, 0, 0};
    int directions[4] = {0, 1, 2, 3};

    ShuffleDirections(directions);

    for (int i = 0; i < 4; i++)
    {
        int direction = directions[i];
        int nextX = x + dx[direction];
        int nextY = y + dy[direction];

        if (nextX > 0 && nextX < COLS - 1 &&
            nextY > 0 && nextY < ROWS - 1)
        {
            if (map[nextY][nextX] == 1)
            {
                // Open the wall between current and next cell
                int wallX = x + dx[direction] / 2;
                int wallY = y + dy[direction] / 2;
                map[wallY][wallX] = 0;

                GenerateMaze(nextX, nextY);
            }
        }
    }
}

// ============================================================
// DAY 1 - SECTION 5: PLAYER COLLISION AND MOVEMENT
// ============================================================

// DAY 1 - SECTION 5.1: Check whether a grid cell is a wall
int IsWall(int tileX, int tileY)
{
    if (tileX < 0 || tileX >= COLS ||
        tileY < 0 || tileY >= ROWS)
        return 1;

    return map[tileY][tileX] == 1;
}

// DAY 1 - SECTION 5.2: Check whether player can move
int CanMoveTo(float x, float y)
{
    // Check all four corners around the player
    if (IsWall((int)((x - playerRadius) / TILE),
               (int)((y - playerRadius) / TILE))) return 0;

    if (IsWall((int)((x + playerRadius) / TILE),
               (int)((y - playerRadius) / TILE))) return 0;

    if (IsWall((int)((x - playerRadius) / TILE),
               (int)((y + playerRadius) / TILE))) return 0;

    if (IsWall((int)((x + playerRadius) / TILE),
               (int)((y + playerRadius) / TILE))) return 0;

    return 1;
}

// ============================================================
// DAY 3 - SECTION 6: STACK - UNDO PLAYER MOVEMENT
// ============================================================
Vector2 undoStack[STACK_SIZE];
int stackTop = -1;

// DAY 3 - SECTION 6.1: Push old player position
void PushUndo(Vector2 oldPosition)
{
    if (stackTop < STACK_SIZE - 1)
    {
        stackTop++;
        undoStack[stackTop] = oldPosition;
    }
}

// DAY 3 - SECTION 6.2: Undo last saved movement
void UndoMove(void)
{
    if (stackTop >= 0)
    {
        player = undoStack[stackTop];
        stackTop--;
    }
}

// ============================================================
// DAY 3 - SECTION 7: QUEUE - ENEMY PATROL DIRECTIONS
// ============================================================
// Directions: 0 = Right, 1 = Down, 2 = Left, 3 = Up
int enemyQueue[4];
int queueFront = 0;
int queueRear = 0;
int queueCount = 0;

int enemyX = -1, enemyY = -1;
float enemyMoveTimer = 0.0f;
float enemyMoveDelay = 0.45f;

// DAY 3 - SECTION 7.1: Initialize queue
void InitEnemyQueue(void)
{
    queueFront = 0;
    queueRear = 0;
    queueCount = 0;

    for (int i = 0; i < 4; i++)
    {
        enemyQueue[queueRear] = i;
        queueRear = (queueRear + 1) % 4;
        queueCount++;
    }
}

// DAY 3 - SECTION 7.2: Enqueue
void EnqueueDirection(int direction)
{
    if (queueCount < 4)
    {
        enemyQueue[queueRear] = direction;
        queueRear = (queueRear + 1) % 4;
        queueCount++;
    }
}

// DAY 3 - SECTION 7.3: Dequeue
int DequeueDirection(void)
{
    if (queueCount == 0) return -1;

    int direction = enemyQueue[queueFront];
    queueFront = (queueFront + 1) % 4;
    queueCount--;

    return direction;
}

// ============================================================
// DAY 3 - SECTION 8: ENEMY MOVEMENT AND PLAYER HEALTH
// ============================================================
int health = MAX_HEALTH;
float damageCooldown = 0.0f;

// DAY 2/3 - SECTION 8.1: Check whether a tile is occupied
int IsOccupied(int x, int y)
{
    if (x == 1 && y == 1) return 1;
    if (x == exitX && y == exitY) return 1;

    if (keyX >= 0 && x == keyX && y == keyY) return 1;
    if (enemyX >= 0 && x == enemyX && y == enemyY) return 1;

    for (int i = 0; i < TOTAL_COINS; i++)
    {
        if (coinX[i] >= 0 && x == coinX[i] && y == coinY[i])
            return 1;
    }

    return 0;
}

// DAY 2 - SECTION 8.2: Place object on empty floor
void PlaceObject(int *x, int *y)
{
    do
    {
        *x = GetRandomValue(1, COLS - 2);
        *y = GetRandomValue(1, ROWS - 2);
    }
    while (map[*y][*x] == 1 || IsOccupied(*x, *y));
}

// DAY 3 - SECTION 8.3: Move enemy using queue patrol
void UpdateEnemy(float deltaTime)
{
    enemyMoveTimer += deltaTime;
    if (enemyMoveTimer < enemyMoveDelay) return;

    enemyMoveTimer = 0.0f;

    int dx[4] = {1, 0, -1, 0};
    int dy[4] = {0, 1, 0, -1};

    // Try the four queued directions in FIFO order
    for (int attempt = 0; attempt < 4; attempt++)
    {
        int direction = DequeueDirection();
        if (direction == -1) return;

        EnqueueDirection(direction);

        int nextX = enemyX + dx[direction];
        int nextY = enemyY + dy[direction];

        if (!IsWall(nextX, nextY))
        {
            enemyX = nextX;
            enemyY = nextY;
            break;
        }
    }
}

// DAY 3 - SECTION 8.4: Enemy collision and health
void CheckEnemyCollision(float deltaTime)
{
    if (damageCooldown > 0.0f)
        damageCooldown -= deltaTime;

    int playerTileX = (int)(player.x / TILE);
    int playerTileY = (int)(player.y / TILE);

    if (playerTileX == enemyX && playerTileY == enemyY &&
        damageCooldown <= 0.0f)
    {
        health--;
        damageCooldown = 1.0f;
        if (audioReady) PlaySound(hitSound);

        if (health < 0) health = 0;
    }
}

// ============================================================
// DAY 1 + DAY 3 - SECTION 9: PLAYER MOVEMENT
// ============================================================
void MovePlayer(float deltaTime)
{
    Vector2 movement = {0, 0};

    if (IsKeyDown(KEY_W)) movement.y -= 1;
    if (IsKeyDown(KEY_S)) movement.y += 1;
    if (IsKeyDown(KEY_A)) movement.x -= 1;
    if (IsKeyDown(KEY_D)) movement.x += 1;

    // Normalize diagonal movement
    if (movement.x != 0 && movement.y != 0)
    {
        movement.x *= 0.7071f;
        movement.y *= 0.7071f;
    }

    Vector2 oldPosition = player;

    float nextX = player.x + movement.x * playerSpeed * deltaTime;
    float nextY = player.y + movement.y * playerSpeed * deltaTime;

    // Horizontal collision check
    if (CanMoveTo(nextX, player.y))
        player.x = nextX;

    // Vertical collision check
    if (CanMoveTo(player.x, nextY))
        player.y = nextY;

    // Save old position once when player enters another tile
    int oldTileX = (int)(oldPosition.x / TILE);
    int oldTileY = (int)(oldPosition.y / TILE);
    int newTileX = (int)(player.x / TILE);
    int newTileY = (int)(player.y / TILE);

    if (oldTileX != newTileX || oldTileY != newTileY)
        PushUndo(oldPosition);
}

// ============================================================
// DAY 2 - SECTION 10: COLLECT ITEMS AND CHECK WIN
// ============================================================
void CollectItems(void)
{
    int playerTileX = (int)(player.x / TILE);
    int playerTileY = (int)(player.y / TILE);

    // Collect key
    if (!hasKey && playerTileX == keyX && playerTileY == keyY)
    {
        hasKey = 1;
        AddItem("Dungeon Key");
        if (audioReady) PlaySound(keySound);
    }

    // Collect coins
    for (int i = 0; i < TOTAL_COINS; i++)
    {
        if (!coinCollected[i] &&
            playerTileX == coinX[i] &&
            playerTileY == coinY[i])
        {
            coinCollected[i] = 1;
            score += 10;
            AddItem("Gold Coin");
            if (audioReady) PlaySound(coinSound);
        }
    }

    // Win after reaching exit with the key
    if (hasKey && playerTileX == exitX && playerTileY == exitY)
        gameWon = 1;
}

// ============================================================
// DAY 1 + DAY 2 - SECTION 11: DRAW THE DUNGEON MAP
// ============================================================
void DrawDungeon(void)
{
    for (int y = 0; y < ROWS; y++)
    {
        for (int x = 0; x < COLS; x++)
        {
            int screenX = x * TILE;
            int screenY = y * TILE;

            if (map[y][x] == 1)
            {
                DrawRectangle(screenX, screenY, TILE, TILE, DARKGRAY);
            }
            else
            {
                DrawRectangle(screenX, screenY, TILE, TILE,
                              (Color){35, 45, 55, 255});
            }

            DrawRectangleLines(screenX, screenY, TILE, TILE, BLACK);
        }
    }
}

// ============================================================
// DAY 4 - SECTION 12: ANIMATIONS AND GAME HUD
// ============================================================

// DAY 4 - SECTION 12.1: Draw key, coins and exit
void DrawObjects(void)
{
    float pulse = sinf((float)GetTime() * 4.0f);

    if (!hasKey)
    {
        DrawCircle(keyX * TILE + TILE / 2,
                   keyY * TILE + TILE / 2,
                   10 + pulse * 1.5f, GOLD);
    }

    for (int i = 0; i < TOTAL_COINS; i++)
    {
        if (!coinCollected[i])
        {
            DrawCircle(coinX[i] * TILE + TILE / 2,
                       coinY[i] * TILE + TILE / 2,
                       7 + pulse * 1.5f, YELLOW);
        }
    }

    Color exitColor = hasKey ? GREEN : RED;

    DrawRectangle(exitX * TILE + 5,
                  exitY * TILE + 5,
                  TILE - 10,
                  TILE - 10,
                  exitColor);
}

// DAY 4 - SECTION 12.2: Draw animated enemy
void DrawEnemy(void)
{
    float pulse = sinf((float)GetTime() * 5.0f) * 2.0f;
    int centerX = enemyX * TILE + TILE / 2;
    int centerY = enemyY * TILE + TILE / 2;

    DrawCircle(centerX, centerY, 12 + pulse, MAROON);
    DrawCircle(centerX - 4, centerY - 2, 2, WHITE);
    DrawCircle(centerX + 4, centerY - 2, 2, WHITE);
}

// DAY 4 - SECTION 12.3: Draw score, health and inventory
void DrawGameHUD(void)
{
    int panelX = COLS * TILE;

    DrawRectangle(panelX, 0, PANEL_WIDTH, SCREEN_HEIGHT,
                  (Color){20, 25, 35, 255});

    DrawText("DUNGEON ESCAPE", panelX + 18, 25, 20, GOLD);
    DrawText(TextFormat("SCORE: %d", score),
             panelX + 20, 65, 20, YELLOW);
    DrawText(hasKey ? "KEY: YES" : "KEY: NO",
             panelX + 20, 95, 18, WHITE);

    DrawText("HEALTH", panelX + 20, 215, 18, WHITE);

    for (int i = 0; i < MAX_HEALTH; i++)
    {
        Color heartColor = (i < health) ? RED : DARKGRAY;
        DrawRectangle(panelX + 20 + i * 35, 245, 25, 18, heartColor);
    }

    DrawInventory();

    DrawText("WASD: Move", panelX + 20, 430, 16, LIGHTGRAY);
    DrawText("Z: Undo", panelX + 20, 455, 16, LIGHTGRAY);
    DrawText("P: Pause", panelX + 20, 480, 16, LIGHTGRAY);
    DrawText("ESC: Exit Menu", panelX + 20, 505, 16, LIGHTGRAY);
}

// DAY 4 - SECTION 12.4: Draw complete game world
void DrawGameWorld(void)
{
    DrawDungeon();
    DrawObjects();
    DrawEnemy();
    DrawCircleV(player, playerRadius, SKYBLUE);
    DrawGameHUD();
}

// ============================================================
// DAY 4 - SECTION 13: GAME SCREEN STATES
// ============================================================
typedef enum
{
    TITLE,
    PLAYING,
    PAUSED,
    GAME_OVER,
    VICTORY,
    EXIT_CONFIRM
} GameState;

GameState gameState = TITLE;
GameState previousState = TITLE;

// DAY 4 - SECTION 13.1: Title screen
void DrawTitleScreen(void)
{
    DrawRectangle(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT,
                  (Color){10, 15, 25, 255});

    DrawText("DUNGEON ESCAPE", 245, 150, 45, GOLD);
    DrawText("Collect 5 coins and find the golden key",
             230, 230, 20, WHITE);
    DrawText("Reach the green exit to win",
             290, 270, 20, LIGHTGRAY);
    DrawText("PRESS ENTER TO START",
             285, 370, 25, GREEN);
    DrawText("WASD = Move | Z = Undo",
             300, 420, 18, LIGHTGRAY);
}

// DAY 4 - SECTION 13.2: Pause screen
void DrawPauseScreen(void)
{
    DrawRectangle(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT,
                  (Color){0, 0, 0, 180});
    DrawText("GAME PAUSED", 330, 220, 40, YELLOW);
    DrawText("Press P or ENTER to resume",
             280, 300, 22, WHITE);
}

// DAY 4 - SECTION 13.3: Game over screen
void DrawGameOverScreen(void)
{
    DrawRectangle(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT,
                  (Color){0, 0, 0, 190});
    DrawText("GAME OVER", 345, 210, 45, RED);
    DrawText(TextFormat("Final Score: %d", score),
             365, 280, 25, WHITE);
    DrawText("Press R to restart",
             355, 350, 22, YELLOW);
}

// DAY 4 - SECTION 13.4: Victory screen
void DrawVictoryScreen(void)
{
    DrawRectangle(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT,
                  (Color){0, 0, 0, 180});
    DrawText("DUNGEON ESCAPED!", 250, 210, 40, GREEN);
    DrawText(TextFormat("Final Score: %d", score),
             350, 285, 25, YELLOW);
    DrawText("Press R to play again",
             330, 350, 22, WHITE);
}

// DAY 5 - SECTION 13.5: Exit confirmation screen
void DrawExitConfirmation(void)
{
    DrawRectangle(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT,
                  (Color){0, 0, 0, 190});
    DrawText("DO YOU WANT TO EXIT?",
             275, 230, 32, YELLOW);
    DrawText("Y = Yes      N = No",
             330, 300, 24, WHITE);
}

// ============================================================
// DAY 5 - SECTION 14: SOUND EFFECTS
// ============================================================
// DAY 5 - SECTION 14.1: Generate a short tone
Sound CreateTone(float frequency)
{
    Wave wave = GenWaveSine(frequency, 0.15f);
    Sound sound = LoadSoundFromWave(wave);
    UnloadWave(wave);
    return sound;
}

// DAY 5 - SECTION 14.2: Load sounds
void LoadGameSounds(void)
{
    InitAudioDevice();

    if (IsAudioDeviceReady())
    {
        audioReady = 1;
        coinSound = CreateTone(880.0f);
        keySound = CreateTone(660.0f);
        hitSound = CreateTone(180.0f);
        winSound = CreateTone(1000.0f);
    }
}

// DAY 5 - SECTION 14.3: Free sounds
void FreeGameSounds(void)
{
    if (audioReady)
    {
        UnloadSound(coinSound);
        UnloadSound(keySound);
        UnloadSound(hitSound);
        UnloadSound(winSound);
        CloseAudioDevice();
    }
}

// ============================================================
// DAY 5 - SECTION 15: RESTART GAME
// ============================================================
void RestartGame(void)
{
    FreeInventory();

    hasKey = 0;
    score = 0;
    gameWon = 0;
    health = MAX_HEALTH;

    stackTop = -1;
    damageCooldown = 0.0f;
    enemyMoveTimer = 0.0f;

    keyX = -1;
    keyY = -1;
    enemyX = -1;
    enemyY = -1;

    for (int i = 0; i < TOTAL_COINS; i++)
    {
        coinX[i] = -1;
        coinY[i] = -1;
        coinCollected[i] = 0;
    }

    for (int y = 0; y < ROWS; y++)
        for (int x = 0; x < COLS; x++)
            map[y][x] = 1;

    GenerateMaze(1, 1);

    player.x = TILE + TILE / 2;
    player.y = TILE + TILE / 2;

    PlaceObject(&keyX, &keyY);

    for (int i = 0; i < TOTAL_COINS; i++)
        PlaceObject(&coinX[i], &coinY[i]);

    PlaceObject(&enemyX, &enemyY);
    InitEnemyQueue();

    gameState = PLAYING;
}

// ============================================================
// DAY 5 - SECTION 16: UPDATE GAME
// ============================================================
void UpdateGame(float deltaTime)
{
    if (IsKeyPressed(KEY_Z))
        UndoMove();

    MovePlayer(deltaTime);
    CollectItems();
    UpdateEnemy(deltaTime);
    CheckEnemyCollision(deltaTime);

    if (gameWon)
    {
        gameState = VICTORY;
        if (audioReady) PlaySound(winSound);
    }

    if (health <= 0)
        gameState = GAME_OVER;
}

// ============================================================
// DAY 5 - SECTION 17: INITIALIZE GAME
// ============================================================
void InitializeGame(void)
{
    for (int y = 0; y < ROWS; y++)
        for (int x = 0; x < COLS; x++)
            map[y][x] = 1;

    for (int i = 0; i < TOTAL_COINS; i++)
    {
        coinX[i] = -1;
        coinY[i] = -1;
        coinCollected[i] = 0;
    }

    GenerateMaze(1, 1);

    player.x = TILE + TILE / 2;
    player.y = TILE + TILE / 2;

    PlaceObject(&keyX, &keyY);

    for (int i = 0; i < TOTAL_COINS; i++)
        PlaceObject(&coinX[i], &coinY[i]);

    PlaceObject(&enemyX, &enemyY);
    InitEnemyQueue();
}

// ============================================================
// DAY 5 - SECTION 18: MAIN FUNCTION
// ============================================================
int main(void)
{
    srand((unsigned int)time(NULL));

    InitWindow(SCREEN_WIDTH, SCREEN_HEIGHT, "Dungeon Escape");
    SetTargetFPS(60);

    LoadGameSounds();
    InitializeGame();

    int shouldExit = 0;

    // DAY 5 - SECTION 18.1: Main game loop
    while (!WindowShouldClose() && !shouldExit)
    {
        float deltaTime = GetFrameTime();

        // DAY 5 - SECTION 18.2: Exit confirmation input
        if (gameState != EXIT_CONFIRM && IsKeyPressed(KEY_ESCAPE))
        {
            previousState = gameState;
            gameState = EXIT_CONFIRM;
        }

        // DAY 5 - SECTION 18.3: Title screen input
        if (gameState == TITLE)
        {
            if (IsKeyPressed(KEY_ENTER))
                gameState = PLAYING;
        }
        // DAY 5 - SECTION 18.4: Playing state input
        else if (gameState == PLAYING)
        {
            if (IsKeyPressed(KEY_P))
                gameState = PAUSED;
            else
                UpdateGame(deltaTime);
        }
        // DAY 5 - SECTION 18.5: Pause state input
        else if (gameState == PAUSED)
        {
            if (IsKeyPressed(KEY_P) || IsKeyPressed(KEY_ENTER))
                gameState = PLAYING;
        }
        // DAY 5 - SECTION 18.6: Restart input
        else if (gameState == GAME_OVER || gameState == VICTORY)
        {
            if (IsKeyPressed(KEY_R))
                RestartGame();

            if (IsKeyPressed(KEY_ENTER))
                gameState = TITLE;
        }
        // DAY 5 - SECTION 18.7: Exit confirmation input
        else if (gameState == EXIT_CONFIRM)
        {
            if (IsKeyPressed(KEY_Y))
                shouldExit = 1;

            if (IsKeyPressed(KEY_N))
                gameState = previousState;
        }

        // DAY 5 - SECTION 18.8: Draw the current screen
        BeginDrawing();
        ClearBackground(BLACK);

        if (gameState == TITLE)
            DrawTitleScreen();
        else if (gameState == PLAYING)
            DrawGameWorld();
        else if (gameState == PAUSED)
        {
            DrawGameWorld();
            DrawPauseScreen();
        }
        else if (gameState == GAME_OVER)
        {
            DrawGameWorld();
            DrawGameOverScreen();
        }
        else if (gameState == VICTORY)
        {
            DrawGameWorld();
            DrawVictoryScreen();
        }
        else if (gameState == EXIT_CONFIRM)
        {
            if (previousState == TITLE)
                DrawTitleScreen();
            else
                DrawGameWorld();

            DrawExitConfirmation();
        }

        EndDrawing();
    }

    // ========================================================
    // DAY 5 - SECTION 19: CLEANUP
    // ========================================================
    FreeInventory();
    FreeGameSounds();
    CloseWindow();

    return 0;
}
