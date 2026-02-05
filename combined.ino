#include <Adafruit_GFX.h>
#include <Adafruit_PCD8544.h>

/* ================= LCD ================= */
#define LCD_CLK  7
#define LCD_DIN  6
#define LCD_DC   5
#define LCD_CS   4
#define LCD_RST  3

Adafruit_PCD8544 display(LCD_CLK, LCD_DIN, LCD_DC, LCD_CS, LCD_RST);

/* ================= JOYSTICK ================= */
#define JOY_X 0
#define JOY_Y 1
#define JOY_SW 10
#define CENTER 2048

/* ================= GAME SWITCH ================= */
enum ActiveGame { GAME_SNAKE, GAME_TTT };
ActiveGame currentGame = GAME_SNAKE;

#define DOUBLE_PRESS_TIME 350
bool btnLast = HIGH;
bool waitingSecondPress = false;
unsigned long firstPressTime = 0;

/* =====================================================
   ====================== SNAKE ========================
   ===================================================== */
#define DEADZONE 700
#define CELL_SIZE 4
#define GRID_W (84 / CELL_SIZE)
#define GRID_H (48 / CELL_SIZE)
#define MAX_SNAKE 100
#define HUD_ROWS 1
#define GAME_Y_START HUD_ROWS

struct Point { int x; int y; };

Point snake[MAX_SNAKE];
int snakeLen;
Point food;

int dirX = 1, dirY = 0;
bool paused = false;
bool snakeGameOver = false;

unsigned long lastMove = 0;
int speedMs = 220;
bool growSnake = false;
int score = 0;

void resetSnake() {
  score = 0;
  snakeLen = 3;
  snake[0] = {10, 6};
  snake[1] = {9, 6};
  snake[2] = {8, 6};
  dirX = 1; dirY = 0;
  speedMs = 220;
  paused = false;
  snakeGameOver = false;
  spawnFood();
}

void spawnFood() {
  bool ok;
  do {
    ok = true;
    food.x = random(GRID_W);
    food.y = random(GAME_Y_START, GRID_H);
    for (int i = 0; i < snakeLen; i++)
      if (snake[i].x == food.x && snake[i].y == food.y) ok = false;
  } while (!ok);
}

void readJoystickSnake() {
  int x = analogRead(JOY_X) - CENTER;
  int y = analogRead(JOY_Y) - CENTER;

  if (abs(x) > abs(y)) {
    if (x > DEADZONE && dirX != -1) { dirX = 1; dirY = 0; }
    if (x < -DEADZONE && dirX != 1) { dirX = -1; dirY = 0; }
  } else {
    if (y > DEADZONE && dirY != -1) { dirX = 0; dirY = 1; }
    if (y < -DEADZONE && dirY != 1) { dirX = 0; dirY = -1; }
  }
}

void moveSnake() {
  if (growSnake && snakeLen < MAX_SNAKE) {
    snakeLen++; growSnake = false; score++;
  }

  for (int i = snakeLen - 1; i > 0; i--) snake[i] = snake[i - 1];

  snake[0].x += dirX;
  snake[0].y += dirY;

  if (snake[0].x < 0) snake[0].x = GRID_W - 1;
  if (snake[0].x >= GRID_W) snake[0].x = 0;
  if (snake[0].y < GAME_Y_START) snake[0].y = GRID_H - 1;
  if (snake[0].y >= GRID_H) snake[0].y = GAME_Y_START;

  for (int i = 1; i < snakeLen; i++) {
    if (snake[0].x == snake[i].x && snake[0].y == snake[i].y) {
      snakeGameOver = true;
      showSnakeGameOver();
      return;
    }
  }

  if (snake[0].x == food.x && snake[0].y == food.y) {
    growSnake = true;
    spawnFood();
    if (speedMs > 80) speedMs -= 10;
  }
}

void drawSnake() {
  display.clearDisplay();
  for (int i = 0; i < snakeLen; i++)
    display.fillRect(snake[i].x * CELL_SIZE,
                     snake[i].y * CELL_SIZE,
                     CELL_SIZE, CELL_SIZE, BLACK);

  display.fillRect(food.x * CELL_SIZE,
                   food.y * CELL_SIZE,
                   CELL_SIZE, CELL_SIZE, BLACK);

  display.setCursor(60, 0);
  display.print(score);
  display.display();
}

void showSnakeGameOver() {
  display.clearDisplay();
  display.setCursor(18, 10);
  display.print("GAME OVER");
  display.setCursor(18, 22);
  display.print("SCORE:");
  display.print(score);
  display.setCursor(6, 36);
  display.print("PRESS TO RESTART");
  display.display();
}

void handleSnakeButton() {
  static bool last = HIGH;
  bool now = digitalRead(JOY_SW);

  if (last == HIGH && now == LOW) {
    if (snakeGameOver) resetSnake();
    else paused = !paused;
    delay(200);
  }
  last = now;
}

void snakeLoop() {
  if (!paused && !snakeGameOver && millis() - lastMove >= speedMs) {
    readJoystickSnake();
    moveSnake();
    lastMove = millis();
  }
  if (!snakeGameOver) drawSnake();
}

/* =====================================================
   ================= TIC TAC TOE ======================
   ===================================================== */
char board[3][3];
int cursorX = 0, cursorY = 0;

#define DEADZONE_TTT 400

enum GameState { PLAYER_TURN, ESP_DELAY, SHOW_WIN_LINE, SHOW_MESSAGE, WAIT_RESTART };
enum Winner { NONE, PLAYER, ESP_WIN, TIE };

GameState gameState = PLAYER_TURN;
Winner winner = NONE;

unsigned long stateTimer = 0;
int winType = -1;
int playerScore = 0;
int espScore = 0;

void resetTTT() {
  winner = NONE;
  for (int y = 0; y < 3; y++)
    for (int x = 0; x < 3; x++)
      board[y][x] = ' ';
  cursorX = cursorY = 0;
  winType = -1;
  gameState = PLAYER_TURN;
  display.clearDisplay();
  display.display();
}

void readJoystick() {
  static unsigned long lastMove = 0;
  if (millis() - lastMove < 200) return;

  int x = analogRead(JOY_X);
  int y = analogRead(JOY_Y);

  if (x < CENTER - DEADZONE_TTT && cursorX > 0) cursorX--;
  if (x > CENTER + DEADZONE_TTT && cursorX < 2) cursorX++;
  if (y < CENTER - DEADZONE_TTT && cursorY > 0) cursorY--;
  if (y > CENTER + DEADZONE_TTT && cursorY < 2) cursorY++;

  lastMove = millis();
}

bool isBoardFull() {
  for (int y = 0; y < 3; y++)
    for (int x = 0; x < 3; x++)
      if (board[y][x] == ' ') return false;
  return true;
}

bool checkWin(char p) {
  for (int i = 0; i < 3; i++) {
    if (board[i][0]==p && board[i][1]==p && board[i][2]==p) { winType=i; return true; }
    if (board[0][i]==p && board[1][i]==p && board[2][i]==p) { winType=i+3; return true; }
  }
  if (board[0][0]==p && board[1][1]==p && board[2][2]==p) { winType=6; return true; }
  if (board[0][2]==p && board[1][1]==p && board[2][0]==p) { winType=7; return true; }
  return false;
}

void handleClick() {
  static bool last = HIGH;
  bool now = digitalRead(JOY_SW);

  if (last == HIGH && now == LOW && gameState == PLAYER_TURN) {
    if (board[cursorY][cursorX] == ' ') {
      board[cursorY][cursorX] = 'X';

      if (checkWin('X')) {
        winner = PLAYER; playerScore++;
        gameState = SHOW_WIN_LINE;
        stateTimer = millis();
      }
      else if (isBoardFull()) {
        winner = TIE;
        gameState = SHOW_MESSAGE;
        stateTimer = millis();
      }
      else {
        gameState = ESP_DELAY;
        stateTimer = millis();
      }
    }
  }
  last = now;
}

void aiMove() {
  for (int y=0;y<3;y++)
    for (int x=0;x<3;x++)
      if (board[y][x]==' ') { board[y][x]='O'; return; }
}

void handleEspDelay() {
  if (millis() - stateTimer < 1000) return;
  aiMove();

  if (checkWin('O')) {
    winner = ESP_WIN; espScore++;
    gameState = SHOW_WIN_LINE;
    stateTimer = millis();
  }
  else if (isBoardFull()) {
    winner = TIE;
    gameState = SHOW_MESSAGE;
    stateTimer = millis();
  }
  else {
    gameState = PLAYER_TURN;
  }
}

void drawWinLine() {
  if (winType == 0) display.drawLine(0,8,84,8,BLACK);
  if (winType == 1) display.drawLine(0,24,84,24,BLACK);
  if (winType == 2) display.drawLine(0,40,84,40,BLACK);
}

void handleRestart() {
  static bool last = HIGH;
  bool now = digitalRead(JOY_SW);
  if (last == HIGH && now == LOW) resetTTT();
  last = now;
}

void drawBoard() {
  display.drawLine(28,0,28,48,BLACK);
  display.drawLine(56,0,56,48,BLACK);
  display.drawLine(0,16,84,16,BLACK);
  display.drawLine(0,32,84,32,BLACK);

  for (int y=0;y<3;y++)
    for (int x=0;x<3;x++) {
      int px=x*28+14, py=y*16+8;
      if (board[y][x]=='X') {
        display.drawLine(px-5,py-5,px+5,py+5,BLACK);
        display.drawLine(px+5,py-5,px-5,py+5,BLACK);
      }
      if (board[y][x]=='O')
        display.drawCircle(px,py,6,BLACK);
    }

  display.drawRect(cursorX*28+1,cursorY*16+1,26,14,BLACK);
}

void tttLoop() {
  readJoystick();

  switch (gameState) {
    case PLAYER_TURN: handleClick(); break;
    case ESP_DELAY: handleEspDelay(); break;
    case SHOW_WIN_LINE:
      if (millis()-stateTimer>1000) { gameState=SHOW_MESSAGE; stateTimer=millis(); }
      break;
    case SHOW_MESSAGE:
      if (millis()-stateTimer>1000) gameState=WAIT_RESTART;
      break;
    case WAIT_RESTART: handleRestart(); break;
  }

  display.clearDisplay();

  if (gameState==PLAYER_TURN || gameState==ESP_DELAY) drawBoard();
  if (gameState==SHOW_WIN_LINE) { drawBoard(); drawWinLine(); }

  if (gameState==SHOW_MESSAGE) {
    display.setCursor(14,12);
    if (winner==PLAYER) display.print("YOU WIN");
    else if (winner==ESP_WIN) display.print("ESP WINS");
    else display.print("TIE GAME");

    display.setCursor(10,28);
    display.print("YOU:"); display.print(playerScore);
    display.print(" ESP:"); display.print(espScore);
  }

  if (gameState==WAIT_RESTART) {
    display.setCursor(10,20);
    display.print("PRESS TO RESTART");
  }

  display.display();
}

/* =====================================================
   ================= GAME SWITCHER =====================
   ===================================================== */
void handleGameSwitch() {
  bool now = digitalRead(JOY_SW);

  if (btnLast == HIGH && now == LOW) {
    unsigned long t = millis();
    if (waitingSecondPress && t - firstPressTime <= DOUBLE_PRESS_TIME) {
      currentGame = (currentGame == GAME_SNAKE) ? GAME_TTT : GAME_SNAKE;
      display.clearDisplay();
      display.display();
      if (currentGame == GAME_SNAKE) resetSnake();
      else resetTTT();
      waitingSecondPress = false;
    } else {
      waitingSecondPress = true;
      firstPressTime = t;
    }
  }

  if (waitingSecondPress && millis() - firstPressTime > DOUBLE_PRESS_TIME) {
    if (currentGame == GAME_SNAKE) handleSnakeButton();
    waitingSecondPress = false;
  }

  btnLast = now;
}

/* ================= SETUP & LOOP ================= */
void setup() {
  pinMode(JOY_SW, INPUT_PULLUP);
  display.begin();
  display.setContrast(55);
  randomSeed(analogRead(JOY_X));
  resetSnake();
}

void loop() {
  handleGameSwitch();
  if (currentGame == GAME_SNAKE) snakeLoop();
  else tttLoop();
}
