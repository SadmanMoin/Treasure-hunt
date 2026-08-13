#ifdef _WIN32
#ifndef _STDCALL_SUPPORTED
#define _STDCALL_SUPPORTED
#endif
#include <windows.h>
#endif
#include <GL/glut.h>
#include <cmath>
#include <cstring>
#include <cstdio>
#include <cstdlib>
#include <ctime>

// ================== SETTINGS ==================
// Odd sizes keep a solid wall border for the carved maze.
const int COLS = 51;
const int ROWS = 35;
const int TILE = 22;
const int HUD_H = 50;
const int HELP_H = 22;

int windowWidth  = COLS * TILE;
int windowHeight = ROWS * TILE + HUD_H + HELP_H;

// Maze data
// 0 = path, 1 = wall, 2 = treasure
int maze[ROWS][COLS];
bool revealed[ROWS][COLS];

int playerX, playerY;
int treasureX, treasureY;
int mazeNumber = 0;
int stepsTaken = 0;
int pathLength = 0;
int lastTreasureMoveStep = 0;
int treasureShiftCount = 0;
bool missionComplete = false;
bool showHelp = true;

enum GameState {
    STATE_MENU,
    STATE_PLAYING
};

enum Difficulty {
    DIFF_NORMAL,
    DIFF_HARD,
    DIFF_IMPOSSIBLE
};

GameState gameState = STATE_MENU;
Difficulty difficulty = DIFF_NORMAL;
int menuIndex = 0;
int menuHover = -1;

const int IMPOSSIBLE_MOVE_AFTER = 1000;
const int IMPOSSIBLE_MOVE_EVERY = 500;

void revealAround(int px, int py, int radius = 2);
void revealLocalSquare(int px, int py, int size);
void applyVision();
void startGame(Difficulty d);

static int irand(int n) {
    if (n <= 0) return 0;
    return rand() % n;
}

static void shuffle4(int* a) {
    for (int i = 3; i > 0; i--) {
        int j = irand(i + 1);
        int t = a[i];
        a[i] = a[j];
        a[j] = t;
    }
}

// Recursive backtracker: long winding corridors + lots of dead ends.
static void carveMaze(int x, int y) {
    maze[y][x] = 0;

    int order[4] = {0, 1, 2, 3};
    shuffle4(order);

    const int dx[4] = {0, 0, -2, 2};
    const int dy[4] = {-2, 2, 0, 0};

    for (int i = 0; i < 4; i++) {
        int d = order[i];
        int nx = x + dx[d];
        int ny = y + dy[d];
        if (nx > 0 && nx < COLS - 1 && ny > 0 && ny < ROWS - 1 && maze[ny][nx] == 1) {
            maze[y + dy[d] / 2][x + dx[d] / 2] = 0;
            carveMaze(nx, ny);
        }
    }
}

// A few extra openings so wall-following is not a free solve.
static void addLoops(int count) {
    int tries = 0;
    int added = 0;
    while (added < count && tries < count * 40) {
        tries++;
        int x = 1 + irand(COLS - 2);
        int y = 1 + irand(ROWS - 2);
        if (maze[y][x] != 1) continue;

        int openN = (maze[y - 1][x] != 1);
        int openS = (maze[y + 1][x] != 1);
        int openW = (maze[y][x - 1] != 1);
        int openE = (maze[y][x + 1] != 1);
        bool verticalBridge = openN && openS && !openW && !openE;
        bool horizontalBridge = openW && openE && !openN && !openS;
        if (verticalBridge || horizontalBridge) {
            maze[y][x] = 0;
            added++;
        }
    }
}

static int farthestFrom(int sx, int sy, int& outX, int& outY) {
    int dist[ROWS][COLS];
    int qx[ROWS * COLS];
    int qy[ROWS * COLS];

    for (int y = 0; y < ROWS; y++)
        for (int x = 0; x < COLS; x++)
            dist[y][x] = -1;

    int head = 0, tail = 0;
    qx[tail] = sx;
    qy[tail] = sy;
    tail++;
    dist[sy][sx] = 0;

    outX = sx;
    outY = sy;
    int best = 0;
    const int dx[4] = {0, 0, -1, 1};
    const int dy[4] = {-1, 1, 0, 0};

    while (head < tail) {
        int x = qx[head];
        int y = qy[head];
        head++;
        if (dist[y][x] > best) {
            best = dist[y][x];
            outX = x;
            outY = y;
        }
        for (int i = 0; i < 4; i++) {
            int nx = x + dx[i];
            int ny = y + dy[i];
            if (nx < 0 || nx >= COLS || ny < 0 || ny >= ROWS) continue;
            if (maze[ny][nx] == 1 || dist[ny][nx] != -1) continue;
            dist[ny][nx] = dist[y][x] + 1;
            qx[tail] = nx;
            qy[tail] = ny;
            tail++;
        }
    }
    return best;
}

// ================== MAZE DESIGN ==================
void initMaze() {
    mazeNumber++;
    stepsTaken = 0;

    for (int y = 0; y < ROWS; y++)
        for (int x = 0; x < COLS; x++) {
            maze[y][x] = 1;
            revealed[y][x] = false;
        }

    int startCellX = 1 + 2 * irand((COLS - 1) / 2);
    int startCellY = 1 + 2 * irand((ROWS - 1) / 2);
    carveMaze(startCellX, startCellY);
    addLoops(10 + irand(8));

    int corners[4][2] = {
        {1, 1},
        {COLS - 2, 1},
        {1, ROWS - 2},
        {COLS - 2, ROWS - 2}
    };
    int corner = irand(4);
    playerX = corners[corner][0];
    playerY = corners[corner][1];
    if (maze[playerY][playerX] == 1) {
        playerX = startCellX;
        playerY = startCellY;
    }

    pathLength = farthestFrom(playerX, playerY, treasureX, treasureY);
    maze[playerY][playerX] = 0;
    maze[treasureY][treasureX] = 2;

    lastTreasureMoveStep = 0;
    treasureShiftCount = 0;

    applyVision();
}

static const char* difficultyName() {
    if (difficulty == DIFF_HARD) return "HARD";
    if (difficulty == DIFF_IMPOSSIBLE) return "IMPOSSIBLE";
    return "NORMAL";
}

static void relocateTreasure() {
    if (maze[treasureY][treasureX] == 2)
        maze[treasureY][treasureX] = 0;

    int nx, ny;
    farthestFrom(playerX, playerY, nx, ny);
    if (nx == playerX && ny == playerY) {
        for (int y = 1; y < ROWS - 1 && nx == playerX && ny == playerY; y++) {
            for (int x = 1; x < COLS - 1; x++) {
                if (maze[y][x] != 1 && !(x == playerX && y == playerY)) {
                    nx = x;
                    ny = y;
                    break;
                }
            }
        }
    }

    treasureX = nx;
    treasureY = ny;
    maze[treasureY][treasureX] = 2;
    lastTreasureMoveStep = stepsTaken;
    treasureShiftCount++;
}

static bool tryMove(int nx, int ny) {
    if (missionComplete) return false;
    if (nx < 0 || nx >= COLS || ny < 0 || ny >= ROWS) return false;
    if (maze[ny][nx] == 1) return false;

    playerX = nx;
    playerY = ny;
    stepsTaken++;

    applyVision();

    if (maze[playerY][playerX] == 2) {
        missionComplete = true;
        return true;
    }

    if (difficulty == DIFF_IMPOSSIBLE &&
        stepsTaken >= IMPOSSIBLE_MOVE_AFTER &&
        (stepsTaken - IMPOSSIBLE_MOVE_AFTER) % IMPOSSIBLE_MOVE_EVERY == 0) {
        relocateTreasure();
    }
    return true;
}

void startGame(Difficulty d) {
    difficulty = d;
    missionComplete = false;
    gameState = STATE_PLAYING;
    initMaze();
}

// ================== REVEAL SYSTEM ==================
void revealAround(int px, int py, int radius) {
    for (int dy = -radius; dy <= radius; dy++) {
        for (int dx = -radius; dx <= radius; dx++) {
            int nx = px + dx;
            int ny = py + dy;
            if (nx >= 0 && nx < COLS && ny >= 0 && ny < ROWS) {
                if (dx*dx + dy*dy <= radius*radius + 1)
                    revealed[ny][nx] = true;
            }
        }
    }
}

void revealLocalSquare(int px, int py, int size) {
    for (int y = 0; y < ROWS; y++)
        for (int x = 0; x < COLS; x++)
            revealed[y][x] = false;

    int half = size / 2;
    for (int dy = -half; dy <= half; dy++) {
        for (int dx = -half; dx <= half; dx++) {
            int nx = px + dx;
            int ny = py + dy;
            if (nx >= 0 && nx < COLS && ny >= 0 && ny < ROWS)
                revealed[ny][nx] = true;
        }
    }
}

void applyVision() {
    if (difficulty == DIFF_NORMAL)
        revealAround(playerX, playerY, 2);
    else
        revealLocalSquare(playerX, playerY, 5);
}

// ================== DRAWING HELPERS ==================
void drawRect(float x, float y, float w, float h, float r, float g, float b) {
    glColor3f(r, g, b);
    glBegin(GL_QUADS);
        glVertex2f(x, y);
        glVertex2f(x + w, y);
        glVertex2f(x + w, y + h);
        glVertex2f(x, y + h);
    glEnd();
}

void drawCircle(float cx, float cy, float radius, float r, float g, float b) {
    glColor3f(r, g, b);
    glBegin(GL_TRIANGLE_FAN);
        glVertex2f(cx, cy);
        for (int i = 0; i <= 30; i++) {
            float angle = i * 2.0f * 3.14159f / 30;
            glVertex2f(cx + cos(angle) * radius, cy + sin(angle) * radius);
        }
    glEnd();
}

void drawText(float x, float y, const char* text, void* font = GLUT_BITMAP_HELVETICA_18) {
    glRasterPos2f(x, y);
    for (const char* c = text; *c != '\0'; c++) {
        glutBitmapCharacter(font, *c);
    }
}

static void menuLayout(float& boxX, float& boxW, float& firstY, float& boxH, float& gap) {
    boxW = 520;
    boxH = 88;
    gap = 16;
    boxX = (windowWidth - boxW) * 0.5f;
    firstY = 250;
}

// ================== MENU ==================
void displayMenu() {
    drawRect(0, 0, windowWidth, windowHeight, 0.07f, 0.08f, 0.11f);

    glColor3f(1.0f, 0.85f, 0.32f);
    drawText(windowWidth / 2 - 120, 90, "TREASURE MAZE", GLUT_BITMAP_TIMES_ROMAN_24);
    glColor3f(0.65f, 0.7f, 0.85f);
    drawText(windowWidth / 2 - 95, 125, "Choose your hunt", GLUT_BITMAP_HELVETICA_18);

    const char* names[3] = {"NORMAL", "HARD", "IMPOSSIBLE"};
    const char* lines[3] = {
        "Classic fog of war. The map reveals as you walk.",
        "Only a 5x5 around you is visible. The rest stays hidden.",
        "Hard rules. After 1000 steps the treasure moves every 500 steps."
    };

    float boxX, boxW, firstY, boxH, gap;
    menuLayout(boxX, boxW, firstY, boxH, gap);

    for (int i = 0; i < 3; i++) {
        float y = firstY + i * (boxH + gap);
        bool selected = (menuIndex == i) || (menuHover == i);
        if (selected)
            drawRect(boxX - 4, y - 4, boxW + 8, boxH + 8, 0.95f, 0.75f, 0.25f);
        drawRect(boxX, y, boxW, boxH, selected ? 0.16f : 0.12f, selected ? 0.18f : 0.14f, selected ? 0.26f : 0.20f);

        if (i == 0) glColor3f(0.45f, 0.9f, 0.55f);
        else if (i == 1) glColor3f(1.0f, 0.7f, 0.3f);
        else glColor3f(1.0f, 0.4f, 0.4f);
        drawText(boxX + 24, y + 34, names[i], GLUT_BITMAP_HELVETICA_18);

        glColor3f(0.7f, 0.74f, 0.86f);
        drawText(boxX + 24, y + 62, lines[i], GLUT_BITMAP_HELVETICA_12);
    }

    glColor3f(0.5f, 0.55f, 0.7f);
    drawText(windowWidth / 2 - 195, windowHeight - 40,
             "Up / Down to select    Enter to start    ESC to quit",
             GLUT_BITMAP_HELVETICA_12);
}

// ================== DISPLAY ==================
void display() {
    glClear(GL_COLOR_BUFFER_BIT);

    if (gameState == STATE_MENU) {
        displayMenu();
        glutSwapBuffers();
        return;
    }

    // Background
    drawRect(0, 0, windowWidth, windowHeight, 0.08f, 0.09f, 0.12f);

    float playH = (float)(windowHeight - HUD_H - HELP_H);
    float tileW = (float)windowWidth / COLS;
    float tileH = playH / ROWS;
    float tile = tileW < tileH ? tileW : tileH;
    float ox = (windowWidth - tile * COLS) * 0.5f;
    float oy = (float)HUD_H;

    // ===== Maze =====
    for (int y = 0; y < ROWS; y++) {
        for (int x = 0; x < COLS; x++) {
            float px = ox + x * tile;
            float py = oy + y * tile;

            if (!revealed[y][x]) {
                drawRect(px, py, tile, tile, 0.04f, 0.045f, 0.06f);
                continue;
            }

            if (maze[y][x] == 1) {
                drawRect(px, py, tile, tile, 0.18f, 0.22f, 0.32f);
                float pad = tile * 0.12f;
                drawRect(px + pad, py + pad, tile - pad * 2, tile - pad * 2, 0.12f, 0.15f, 0.22f);
            }
            else if (maze[y][x] == 2) {
                drawRect(px, py, tile, tile, 0.15f, 0.18f, 0.22f);
                float pad = tile * 0.18f;
                drawRect(px + pad, py + pad, tile - pad * 2, tile - pad * 2, 0.95f, 0.75f, 0.2f);
                drawCircle(px + tile * 0.5f, py + tile * 0.5f, tile * 0.22f, 1.0f, 0.9f, 0.4f);
            }
            else {
                drawRect(px, py, tile, tile, 0.13f, 0.16f, 0.22f);
            }
        }
    }

    // ===== Player =====
    float px = ox + playerX * tile;
    float py = oy + playerY * tile;
    drawCircle(px + tile * 0.5f, py + tile * 0.5f, tile * 0.38f, 0.95f, 0.35f, 0.25f);
    drawCircle(px + tile * 0.5f, py + tile * 0.5f, tile * 0.22f, 1.0f, 0.55f, 0.4f);

    // ===== HUD Bar =====
    drawRect(0, 0, windowWidth, HUD_H, 0.12f, 0.14f, 0.2f);
    glColor3f(0.7f, 0.75f, 0.9f);
    char title[80];
    sprintf(title, "TREASURE MAZE  |  %s  |  Maze #%d", difficultyName(), mazeNumber);
    drawText(15, 32, title);

    char status[160];
    if (missionComplete) {
        glColor3f(0.3f, 1.0f, 0.5f);
        sprintf(status, "DONE in %d steps  |  R = New Maze", stepsTaken);
        drawText(windowWidth - 300, 32, status);
    } else if (difficulty == DIFF_IMPOSSIBLE) {
        glColor3f(1.0f, 0.55f, 0.45f);
        if (stepsTaken < IMPOSSIBLE_MOVE_AFTER) {
            sprintf(status, "Steps: %d   Shift in %d", stepsTaken, IMPOSSIBLE_MOVE_AFTER - stepsTaken);
        } else {
            int nextAt = IMPOSSIBLE_MOVE_AFTER;
            while (nextAt <= stepsTaken) nextAt += IMPOSSIBLE_MOVE_EVERY;
            sprintf(status, "Steps: %d   Next shift: %d", stepsTaken, nextAt - stepsTaken);
        }
        drawText(windowWidth - 280, 32, status);
    } else {
        glColor3f(0.6f, 0.7f, 0.85f);
        sprintf(status, "Steps: %d   Pos: %d,%d", stepsTaken, playerX, playerY);
        drawText(windowWidth - 250, 32, status);
    }

    drawRect(0, windowHeight - HELP_H, windowWidth, HELP_H, 0.10f, 0.12f, 0.16f);
    if (showHelp && !missionComplete) {
        glColor3f(0.5f, 0.55f, 0.7f);
        if (lastTreasureMoveStep > 0 && lastTreasureMoveStep == stepsTaken)
            drawText(15, windowHeight - 16, "The treasure shifted to a new location!");
        else
            drawText(15, windowHeight - 16, "WASD / Arrows move   |   R = New Maze   |   ESC = Menu");
    }

    // Mission Complete Overlay
    if (missionComplete) {
        glColor4f(0.05f, 0.07f, 0.12f, 0.75f);
        glBegin(GL_QUADS);
            glVertex2f(0, HUD_H);
            glVertex2f(windowWidth, HUD_H);
            glVertex2f(windowWidth, windowHeight - HELP_H);
            glVertex2f(0, windowHeight - HELP_H);
        glEnd();

        glColor3f(1.0f, 0.85f, 0.3f);
        drawText(windowWidth/2 - 110, windowHeight/2 - 20, "MISSION COMPLETE!", GLUT_BITMAP_TIMES_ROMAN_24);
        glColor3f(0.8f, 0.85f, 1.0f);
        drawText(windowWidth/2 - 90, windowHeight/2 + 20, "You found the Treasure!", GLUT_BITMAP_HELVETICA_18);
        drawText(windowWidth/2 - 90, windowHeight/2 + 50, "R = New Maze    ESC = Menu", GLUT_BITMAP_HELVETICA_12);
    }

    glutSwapBuffers();
}

static int menuIndexAt(int mx, int my) {
    float boxX, boxW, firstY, boxH, gap;
    menuLayout(boxX, boxW, firstY, boxH, gap);
    for (int i = 0; i < 3; i++) {
        float y = firstY + i * (boxH + gap);
        if (mx >= boxX && mx <= boxX + boxW && my >= y && my <= y + boxH)
            return i;
    }
    return -1;
}

// ================== INPUT ==================
void keyboard(unsigned char key, int x, int y) {
    if (gameState == STATE_MENU) {
        if (key == 27) exit(0);
        if (key == '\r' || key == '\n' || key == ' ') {
            startGame((Difficulty)menuIndex);
            glutPostRedisplay();
            return;
        }
        if (key == '1') { startGame(DIFF_NORMAL); glutPostRedisplay(); return; }
        if (key == '2') { startGame(DIFF_HARD); glutPostRedisplay(); return; }
        if (key == '3') { startGame(DIFF_IMPOSSIBLE); glutPostRedisplay(); return; }
        return;
    }

    if (key == 27) {
        gameState = STATE_MENU;
        glutPostRedisplay();
        return;
    }

    if (key == 'r' || key == 'R') {
        startGame(difficulty);
        glutPostRedisplay();
        return;
    }

    if (key == 'h' || key == 'H') {
        showHelp = !showHelp;
        glutPostRedisplay();
        return;
    }

    int nx = playerX;
    int ny = playerY;
    if (key == 'w' || key == 'W') ny--;
    if (key == 's' || key == 'S') ny++;
    if (key == 'a' || key == 'A') nx--;
    if (key == 'd' || key == 'D') nx++;

    if (nx != playerX || ny != playerY) {
        if (tryMove(nx, ny))
            glutPostRedisplay();
    }
}

void specialKeys(int key, int x, int y) {
    if (gameState == STATE_MENU) {
        if (key == GLUT_KEY_UP) {
            menuIndex = (menuIndex + 2) % 3;
            glutPostRedisplay();
        } else if (key == GLUT_KEY_DOWN) {
            menuIndex = (menuIndex + 1) % 3;
            glutPostRedisplay();
        }
        return;
    }

    int nx = playerX;
    int ny = playerY;
    if (key == GLUT_KEY_UP)    ny--;
    if (key == GLUT_KEY_DOWN)  ny++;
    if (key == GLUT_KEY_LEFT)  nx--;
    if (key == GLUT_KEY_RIGHT) nx++;

    if (tryMove(nx, ny))
        glutPostRedisplay();
}

void mouse(int button, int state, int x, int y) {
    if (gameState != STATE_MENU || button != GLUT_LEFT_BUTTON || state != GLUT_DOWN)
        return;
    int hit = menuIndexAt(x, y);
    if (hit >= 0) {
        menuIndex = hit;
        startGame((Difficulty)hit);
        glutPostRedisplay();
    }
}

void mouseMove(int x, int y) {
    if (gameState != STATE_MENU) return;
    int hit = menuIndexAt(x, y);
    if (hit != menuHover) {
        menuHover = hit;
        if (hit >= 0) menuIndex = hit;
        glutPostRedisplay();
    }
}

void reshape(int w, int h) {
    glViewport(0, 0, w, h);
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    gluOrtho2D(0, w, h, 0);
    glMatrixMode(GL_MODELVIEW);
    windowWidth = w;
    windowHeight = h;
}

// ================== MAIN ==================
int main(int argc, char** argv) {
    glutInit(&argc, argv);
    glutInitDisplayMode(GLUT_DOUBLE | GLUT_RGB);
    glutInitWindowSize(windowWidth, windowHeight);
    glutInitWindowPosition(100, 80);
    glutCreateWindow("Treasure Maze - Professional Edition");

    glClearColor(0.08f, 0.09f, 0.12f, 1.0f);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    srand((unsigned)time(NULL));

    glutDisplayFunc(display);
    glutReshapeFunc(reshape);
    glutKeyboardFunc(keyboard);
    glutSpecialFunc(specialKeys);
    glutMouseFunc(mouse);
    glutPassiveMotionFunc(mouseMove);

    glutMainLoop();
    return 0;
}
