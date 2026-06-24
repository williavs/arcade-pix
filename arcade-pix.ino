// arcade-pix — ESP32-C3 + 8x32 WS2812 + 2x KY-040 encoders
// Three games: Pong, Snake, Tetris. Double-press either encoder = next game.
// No WiFi, no host. One file.
//
// STATUS: compiles. Pong play-tested; Snake/Tetris fresh — calibrate orientation/controls on hw.

#include <Adafruit_NeoPixel.h>

// ---- panel (physical: 32 long x 8 tall) ----
#define PW 32
#define PH 8
#define LED_COUNT (PW * PH)
#define PIN_LED 5
#define BRIGHTNESS 40

// ---- encoders ----
#define A_CLK 0
#define A_DT  1
#define A_SW  3
#define B_CLK 4
#define B_DT  6
#define B_SW  7
#define DOUBLE_MS 350

Adafruit_NeoPixel strip(LED_COUNT, PIN_LED, NEO_GRB + NEO_KHZ800);

// ---- KY-040 (struct up top so the .ino prototype gen sees it) ----
struct Enc {
  uint8_t clk, dt, sw;
  int pos, posRead;
  uint8_t lastClk;
  bool lastSw;
  bool clicked, dbl;
  uint32_t lastClickT;
};
Enc encA, encB;

// Column-zigzag map for the BTF 8x32 ECO flex (Adafruit 2294 clone), origin top-left.
// x=0..31 (long), y=0..7 (short), +y down. Flip (PH-1-y)/y halves if vertically mirrored.
uint16_t xy(int x, int y) {
  if (x < 0 || x >= PW || y < 0 || y >= PH) return 0;
  return (x & 1) ? x * PH + (PH - 1 - y) : x * PH + y;
}

void encInit(Enc& e, uint8_t clk, uint8_t dt, uint8_t sw) {
  e.clk = clk; e.dt = dt; e.sw = sw; e.pos = e.posRead = 0;
  e.clicked = e.dbl = false; e.lastClickT = 0;
  pinMode(clk, INPUT_PULLUP); pinMode(dt, INPUT_PULLUP); pinMode(sw, INPUT_PULLUP);
  e.lastClk = digitalRead(clk); e.lastSw = digitalRead(sw);
}
void encPoll(Enc& e) {
  uint8_t c = digitalRead(e.clk);
  if (c != e.lastClk && c == LOW) e.pos += (digitalRead(e.dt) != c) ? 1 : -1;
  e.lastClk = c;
  bool s = digitalRead(e.sw);
  if (!s && e.lastSw) {                       // press edge (active low)
    uint32_t now = millis();
    if (now - e.lastClickT < DOUBLE_MS) e.dbl = true;
    e.lastClickT = now;
    e.clicked = true;
  }
  e.lastSw = s;
}
bool encClick(Enc& e)  { bool c = e.clicked; e.clicked = false; return c; }
bool encDouble(Enc& e) { bool d = e.dbl; e.dbl = false; return d; }
int  encDelta(Enc& e)  { int d = e.pos - e.posRead; e.posRead = e.pos; return d; }

// ===================== PONG =====================
#define PADDLE_H 3
struct Pong { int p1y, p2y; float bx, by, vx, vy; uint8_t s1, s2; } pong;
void pongReset(bool toLeft) {
  pong.bx = PW / 2.0f; pong.by = PH / 2.0f;
  pong.vx = toLeft ? -0.20f : 0.20f;     // start slow; accelerates on each volley
  pong.vy = (random(2) ? 0.13f : -0.13f);
}
void pongAccel() {                        // speed up on every paddle hit (capped)
  pong.vx *= 1.08f; pong.vy *= 1.08f;
  float m = 0.85f;
  if (pong.vx > m) pong.vx = m; if (pong.vx < -m) pong.vx = -m;
}
void pongInit() {
  pong.p1y = pong.p2y = (PH - PADDLE_H) / 2;
  pong.s1 = pong.s2 = 0;
  encA.pos = pong.p1y; encB.pos = pong.p2y;
  pongReset(random(2));
}
void ballSplat(int px, int py, float w) {
  if (px < 0 || px >= PW || py < 0 || py >= PH || w <= 0) return;
  uint8_t v = (uint8_t)(255 * w);
  strip.setPixelColor(xy(px, py), strip.Color(v, v, v));
}
void pongStep() {
  static uint32_t t = 0;
  if (millis() - t < 33) return;
  t = millis();
  pong.p1y = constrain(encA.pos, 0, PH - PADDLE_H);
  pong.p2y = constrain(encB.pos, 0, PH - PADDLE_H);
  pong.bx += pong.vx; pong.by += pong.vy;
  if (pong.by < 0) { pong.by = 0; pong.vy = -pong.vy; }
  if (pong.by > PH - 1) { pong.by = PH - 1; pong.vy = -pong.vy; }
  if (pong.bx <= 1 && pong.vx < 0) {
    if (pong.by >= pong.p1y - 0.5f && pong.by <= pong.p1y + PADDLE_H - 0.5f) { pong.vx = -pong.vx; pong.bx = 1; pongAccel(); }
    else if (pong.bx < 0) { pong.s2++; pongReset(false); }
  }
  if (pong.bx >= PW - 2 && pong.vx > 0) {
    if (pong.by >= pong.p2y - 0.5f && pong.by <= pong.p2y + PADDLE_H - 0.5f) { pong.vx = -pong.vx; pong.bx = PW - 2; pongAccel(); }
    else if (pong.bx > PW - 1) { pong.s1++; pongReset(true); }
  }
  strip.clear();
  uint32_t c1 = strip.Color(0, 180, 200), c2 = strip.Color(200, 0, 120);
  for (int i = 0; i < PADDLE_H; i++) {
    strip.setPixelColor(xy(0, pong.p1y + i), c1);
    strip.setPixelColor(xy(PW - 1, pong.p2y + i), c2);
  }
  int x0 = (int)floorf(pong.bx), y0 = (int)floorf(pong.by);
  float dx = pong.bx - x0, dy = pong.by - y0;
  ballSplat(x0, y0, (1 - dx) * (1 - dy)); ballSplat(x0 + 1, y0, dx * (1 - dy));
  ballSplat(x0, y0 + 1, (1 - dx) * dy);    ballSplat(x0 + 1, y0 + 1, dx * dy);
  strip.show();
}

// ===================== SNAKE (landscape 32x8) =====================
// Encoder A: turn right/left to steer (relative). Eat food, grow, don't hit self/walls.
struct Snake { int x[PW * PH], y[PW * PH]; int len; int dir; int fx, fy; bool dead; } snk;
const int DX[4] = {1, 0, -1, 0}, DY[4] = {0, 1, 0, -1};
void snakeFood() {
  while (true) {
    int fx = random(PW), fy = random(PH); bool on = false;
    for (int i = 0; i < snk.len; i++) if (snk.x[i] == fx && snk.y[i] == fy) { on = true; break; }
    if (!on) { snk.fx = fx; snk.fy = fy; return; }
  }
}
void snakeInit() {
  snk.len = 4; snk.dir = 0; snk.dead = false;
  for (int i = 0; i < snk.len; i++) { snk.x[i] = 4 - i; snk.y[i] = PH / 2; }
  encDelta(encA);
  snakeFood();
}
void snakeStep() {
  static uint32_t t = 0;
  int d = encDelta(encA);
  while (d > 0) { snk.dir = (snk.dir + 1) & 3; d--; }   // turn right
  while (d < 0) { snk.dir = (snk.dir + 3) & 3; d++; }   // turn left
  int iv = constrain(180 - (snk.len - 4) * 5, 55, 180);   // start slow, speed up as it grows
  if (millis() - t < (uint32_t)iv) return;
  t = millis();
  if (snk.dead) { snakeInit(); return; }
  int nx = (snk.x[0] + DX[snk.dir] + PW) % PW;             // wrap through walls
  int ny = (snk.y[0] + DY[snk.dir] + PH) % PH;
  for (int i = 0; i < snk.len && !snk.dead; i++) if (snk.x[i] == nx && snk.y[i] == ny) snk.dead = true;
  if (snk.dead) {                                       // death flash
    for (int i = 0; i < snk.len; i++) strip.setPixelColor(xy(snk.x[i], snk.y[i]), strip.Color(120, 0, 0));
    strip.show(); return;
  }
  bool grow = (nx == snk.fx && ny == snk.fy);
  for (int i = (grow ? snk.len : snk.len - 1); i > 0; i--) { snk.x[i] = snk.x[i - 1]; snk.y[i] = snk.y[i - 1]; }
  if (grow) { snk.len++; snakeFood(); }
  snk.x[0] = nx; snk.y[0] = ny;
  strip.clear();
  strip.setPixelColor(xy(snk.fx, snk.fy), strip.Color(200, 0, 0));
  for (int i = 0; i < snk.len; i++)
    strip.setPixelColor(xy(snk.x[i], snk.y[i]), i == 0 ? strip.Color(180, 255, 180) : strip.Color(0, 160, 0));
  strip.show();
}

// ===================== TETRIS (portrait 8 wide x 32 tall) =====================
#define TET_W 8
#define TET_H 32
const uint8_t PIECES[7][4][2] = {
  {{0,1},{1,1},{2,1},{3,1}}, // I
  {{0,0},{0,1},{1,1},{2,1}}, // J
  {{2,0},{0,1},{1,1},{2,1}}, // L
  {{1,0},{2,0},{1,1},{2,1}}, // O
  {{1,0},{2,0},{0,1},{1,1}}, // S
  {{1,0},{0,1},{1,1},{2,1}}, // T
  {{0,0},{1,0},{1,1},{2,1}}, // Z
};
const uint8_t PCOL[7][3] = {
  {0,200,200},{0,0,220},{220,110,0},{200,200,0},{0,200,0},{160,0,200},{220,0,0}
};
struct Tetris { uint8_t field[TET_H][TET_W]; int type, rot, px, py; bool over; } tet;

// map tetris (col 0..7, row 0..31) to the physical panel. Flip (31-r) if upside down.
uint16_t tetXY(int c, int r) { return xy(r, c); }

void pieceCells(int type, int rot, int px, int py, int out[4][2]) {
  for (int i = 0; i < 4; i++) {
    int x = PIECES[type][i][0], y = PIECES[type][i][1];
    for (int r = 0; r < (rot & 3); r++) { int nx = 3 - y, ny = x; x = nx; y = ny; }  // CW in 4x4
    out[i][0] = px + x; out[i][1] = py + y;
  }
}
bool tetCollide(int type, int rot, int px, int py) {
  int c[4][2]; pieceCells(type, rot, px, py, c);
  for (int i = 0; i < 4; i++) {
    int x = c[i][0], y = c[i][1];
    if (x < 0 || x >= TET_W || y >= TET_H) return true;
    if (y >= 0 && tet.field[y][x]) return true;
  }
  return false;
}
void tetSpawn() {
  tet.type = random(7); tet.rot = 0; tet.px = TET_W / 2 - 2; tet.py = -1;
  if (tetCollide(tet.type, tet.rot, tet.px, tet.py)) tet.over = true;
}
void tetClearLines() {
  for (int y = TET_H - 1; y >= 0; y--) {
    bool full = true;
    for (int x = 0; x < TET_W; x++) if (!tet.field[y][x]) { full = false; break; }
    if (full) {
      for (int yy = y; yy > 0; yy--) for (int x = 0; x < TET_W; x++) tet.field[yy][x] = tet.field[yy - 1][x];
      for (int x = 0; x < TET_W; x++) tet.field[0][x] = 0;
      y++;  // recheck same row
    }
  }
}
void tetLock() {
  int c[4][2]; pieceCells(tet.type, tet.rot, tet.px, tet.py, c);
  for (int i = 0; i < 4; i++) if (c[i][1] >= 0) tet.field[c[i][1]][c[i][0]] = tet.type + 1;
  tetClearLines();
  tetSpawn();
}
void tetrisInit() {
  for (int y = 0; y < TET_H; y++) for (int x = 0; x < TET_W; x++) tet.field[y][x] = 0;
  tet.over = false;
  encDelta(encA);
  tetSpawn();
}
void tetrisStep() {
  static uint32_t t = 0;
  // controls (every loop): encA turn = move L/R, encA click = rotate, encB click = hard drop
  int d = encDelta(encA);
  while (d > 0) { if (!tetCollide(tet.type, tet.rot, tet.px + 1, tet.py)) tet.px++; d--; }
  while (d < 0) { if (!tetCollide(tet.type, tet.rot, tet.px - 1, tet.py)) tet.px--; d++; }
  if (encClick(encA)) { int nr = (tet.rot + 1) & 3; if (!tetCollide(tet.type, nr, tet.px, tet.py)) tet.rot = nr; }
  if (encClick(encB)) { while (!tetCollide(tet.type, tet.rot, tet.px, tet.py + 1)) tet.py++; tetLock(); }

  if (millis() - t < 450) { }  // gravity tick below; keep rendering responsive
  else {
    t = millis();
    if (tet.over) { tetrisInit(); return; }
    if (!tetCollide(tet.type, tet.rot, tet.px, tet.py + 1)) tet.py++;
    else tetLock();
  }

  strip.clear();
  for (int y = 0; y < TET_H; y++) for (int x = 0; x < TET_W; x++)
    if (tet.field[y][x]) { const uint8_t* col = PCOL[tet.field[y][x] - 1]; strip.setPixelColor(tetXY(x, y), strip.Color(col[0], col[1], col[2])); }
  int c[4][2]; pieceCells(tet.type, tet.rot, tet.px, tet.py, c);
  const uint8_t* col = PCOL[tet.type];
  for (int i = 0; i < 4; i++) if (c[i][1] >= 0) strip.setPixelColor(tetXY(c[i][0], c[i][1]), strip.Color(col[0], col[1], col[2]));
  strip.show();
}

// ===================== framework =====================
enum { G_PONG, G_SNAKE, G_TETRIS, G_COUNT };
int game = G_PONG;
void gameInit() {
  if (game == G_PONG) pongInit();
  else if (game == G_SNAKE) snakeInit();
  else tetrisInit();
}
void gameStep() {
  if (game == G_PONG) pongStep();
  else if (game == G_SNAKE) snakeStep();
  else tetrisStep();
}

void setup() {
  Serial.begin(115200);
  strip.begin(); strip.setBrightness(BRIGHTNESS); strip.clear(); strip.show();
  encInit(encA, A_CLK, A_DT, A_SW);
  encInit(encB, B_CLK, B_DT, B_SW);
  randomSeed(micros());
  gameInit();
  Serial.println("arcade-pix up: pong/snake/tetris. double-press an encoder to switch.");
}

void loop() {
  encPoll(encA); encPoll(encB);
  if (encDouble(encA) || encDouble(encB)) {        // double-press = next game
    game = (game + 1) % G_COUNT;
    encA.clicked = encB.clicked = false;           // swallow the clicks that came with it
    gameInit();
    Serial.printf("game -> %d\n", game);
  }
  gameStep();
  delay(1);   // yield so USB-Serial-JTAG stays responsive (keeps auto-flash-reset working)
}
