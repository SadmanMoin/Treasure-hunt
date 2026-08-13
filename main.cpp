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
bool missionComplete = false;
bool showHelp = true;

void revealAround(int px, int py, int radius = 2);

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

    revealAround(playerX, playerY, 2);
}

// ================== REVEAL SYSTEM ==================
void revealAround(int px, int py, int radius) {
    for (int dy = -radius; dy <= radius; dy++) {
        for (int dx = -radius; dx <= radius; dx++) {
            int nx = px + dx;
            int ny = py + dy;
            if (nx >= 0 && nx < COLS && ny >= 0 && ny < ROWS) {
                // circular-ish reveal
                if (dx*dx + dy*dy <= radius*radius + 1)
                    revealed[ny][nx] = true;
            }
        }
    }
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

// ================== DISPLAY ==================
void display() {
    glClear(GL_COLOR_BUFFER_BIT);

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
    sprintf(title, "TREASURE MAZE  |  Maze #%d  |  Find the Golden Treasure", mazeNumber);
    drawText(15, 32, title);

    char status[120];
    if (missionComplete) {
        glColor3f(0.3f, 1.0f, 0.5f);
        sprintf(status, "DONE in %d steps  |  R = New Maze", stepsTaken);
        drawText(windowWidth - 300, 32, status);
    } else {
        glColor3f(0.6f, 0.7f, 0.85f);
        sprintf(status, "Steps: %d   Pos: %d,%d", stepsTaken, playerX, playerY);
        drawText(windowWidth - 250, 32, status);
    }

    drawRect(0, windowHeight - HELP_H, windowWidth, HELP_H, 0.10f, 0.12f, 0.16f);
    if (showHelp && !missionComplete) {
        glColor3f(0.5f, 0.55f, 0.7f);
        drawText(15, windowHeight - 16, "Arrow Keys / WASD to Move   |   R = New Maze   |   H = Toggle Help");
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
        drawText(windowWidth/2 - 70, windowHeight/2 + 50, "Press R to Play Again", GLUT_BITMAP_HELVETICA_12);
    }

    glutSwapBuffers();
}

// ================== INPUT ==================
void keyboard(unsigned char key, int x, int y) {
    if (key == 27) exit(0); // ESC

    if (key == 'r' || key == 'R') {
        initMaze();
        missionComplete = false;
        glutPostRedisplay();
        return;
    }

    if (key == 'h' || key == 'H') {
        showHelp = !showHelp;
        glutPostRedisplay();
        return;
    }

    if (missionComplete) return;

    int nx = playerX;
    int ny = playerY;

    if (key == 'w' || key == 'W') ny--;
    if (key == 's' || key == 'S') ny++;
    if (key == 'a' || key == 'A') nx--;
    if (key == 'd' || key == 'D') nx++;

    if (nx >= 0 && nx < COLS && ny >= 0 && ny < ROWS && maze[ny][nx] != 1) {
        playerX = nx;
        playerY = ny;
        stepsTaken++;
        revealAround(playerX, playerY, 2);

        if (maze[playerY][playerX] == 2) {
            missionComplete = true;
        }
        glutPostRedisplay();
    }
}

void specialKeys(int key, int x, int y) {
    if (missionComplete) return;

    int nx = playerX;
    int ny = playerY;

    if (key == GLUT_KEY_UP)    ny--;
    if (key == GLUT_KEY_DOWN)  ny++;
    if (key == GLUT_KEY_LEFT)  nx--;
    if (key == GLUT_KEY_RIGHT) nx++;

    if (nx >= 0 && nx < COLS && ny >= 0 && ny < ROWS && maze[ny][nx] != 1) {
        playerX = nx;
        playerY = ny;
        stepsTaken++;
        revealAround(playerX, playerY, 2);

        if (maze[playerY][playerX] == 2) {
            missionComplete = true;
        }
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
    initMaze();

    glutDisplayFunc(display);
    glutReshapeFunc(reshape);
    glutKeyboardFunc(keyboard);
    glutSpecialFunc(specialKeys);

    glutMainLoop();
    return 0;
}
