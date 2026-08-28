#include <stdio.h>
#include <stdlib.h>
#include <stdbool.h>
#include <string.h>
#include <unistd.h>
#include <termios.h>
#include <time.h>

#define WIDTH 30
#define HEIGHT 20
#define NAPTIME 150
#define MAX_SEGMENTS (WIDTH * HEIGHT)
#define INITIAL_SNAKE_LENGTH 1
#define BCHAR '.'
#define SCHAR '#'
#define SCHARUP '^'
#define SCHARDOWN 'v'
#define SCHARLEFT '<'
#define SCHARRIGHT '>'
#define ACHAR 'O'
#define BORDER '#'

// Cores (agora via codigos ANSI, mantendo os mesmos nomes/valores do original)
#define COR_PADRAO 7
#define COR_AMARELO 14
#define COR_VERMELHO 12
#define COR_ROXO 13

// Structs para guardar as posicoes da cabeca e segmentos da cauda da cobra
enum snakeDirection {UP, DOWN, LEFT, RIGHT};

typedef struct snakeHead
{
    int xPos;
    int yPos;
    enum snakeDirection localDirection;
} snakeHead;

// Variaveis globais

// Cabeca da cobra
snakeHead snake;

// Array da cauda
snakeHead tail[MAX_SEGMENTS];

// Maca
snakeHead apple;

// Array 2d representando o tabuleiro
char board[WIDTH][HEIGHT];

// Comprimento da cobra
int snakeLength = INITIAL_SNAKE_LENGTH;

// Direcao inicial da cobra
enum snakeDirection direction = RIGHT;

// Estado original do terminal (usado pra restaurar ao sair, substitui HANDLE hConsole)
struct termios orig_termios;

// Prototipos de funcoes
void gotoxy(int x, int y);
void setColor(int cor);
void hideCursor(void);
void showCursor(void);
void enableRawMode(void);
void disableRawMode(void);
int waitKey(void);
void initBoard(void);
void drawBoard(void);
void drawStart(void);
void drawGameOver(void);
void initSnake(void);
void moveSnakeHead(void);
void drawSnakeHeadOnBoard(void);
void drawSnakeHeadOnBoardDirectional(void);
void storeTailPos(void);
void eraseTail(void);
void drawTailOnBoard(void);
void generateApple(void);
void appleCheck(void);
bool collisionCheck(void);
bool wallCollisionCheck(void);
void getInput(void);

// --- Funcoes de console (substituem windows.h/conio.h) ---

void gotoxy(int x, int y)
{
    // ANSI usa linha;coluna, 1-indexado (diferente do COORD do Windows, que e 0-indexado)
    printf("\033[%d;%dH", y + 1, x + 1);
}

void setColor(int cor)
{
    switch (cor)
    {
        case COR_PADRAO:
            printf("\033[0m");
            break;
        case COR_AMARELO:
            printf("\033[93m");
            break;
        case COR_VERMELHO:
            printf("\033[91m");
            break;
        case COR_ROXO:
            printf("\033[95m");
            break;
    }
}

void hideCursor(void)
{
    printf("\033[?25l");
    fflush(stdout);
}

void showCursor(void)
{
    printf("\033[?25h");
    fflush(stdout);
}

// Restaura o terminal ao estado original (chamado automaticamente ao sair, via atexit)
void disableRawMode(void)
{
    tcsetattr(STDIN_FILENO, TCSANOW, &orig_termios);
}

// Coloca o terminal em modo "raw" nao-bloqueante:
// substitui _kbhit()+_getch() do conio.h numa unica configuracao
void enableRawMode(void)
{
    tcgetattr(STDIN_FILENO, &orig_termios);
    atexit(disableRawMode);

    struct termios raw = orig_termios;
    raw.c_lflag &= ~(ECHO | ICANON);
    raw.c_cc[VMIN]  = 0; // read() nao bloqueia: retorna na hora, com 0 ou 1 byte
    raw.c_cc[VTIME] = 0;
    tcsetattr(STDIN_FILENO, TCSANOW, &raw);
}

// Espera bloqueando por uma tecla (substitui o _getch() usado na tela inicial)
int waitKey(void)
{
    struct termios blocking = orig_termios;
    blocking.c_lflag &= ~(ECHO | ICANON);
    blocking.c_cc[VMIN]  = 1; // agora sim bloqueia ate ter 1 tecla
    blocking.c_cc[VTIME] = 0;
    tcsetattr(STDIN_FILENO, TCSANOW, &blocking);

    unsigned char ch;
    read(STDIN_FILENO, &ch, 1);

    // Volta pro modo nao-bloqueante padrao do jogo
    struct termios raw = orig_termios;
    raw.c_lflag &= ~(ECHO | ICANON);
    raw.c_cc[VMIN]  = 0;
    raw.c_cc[VTIME] = 0;
    tcsetattr(STDIN_FILENO, TCSANOW, &raw);

    return ch;
}

int main(void)
{
    enableRawMode();
    srand((unsigned int)time(NULL));

    // Tela inicial
    drawStart();
    waitKey();
    system("clear");

    // Inicializa o tabuleiro
    initBoard();

    //inicia a posicão da cobra
    initSnake();

    // Adiciona uma maca
    generateApple();

    // O jogo ainda ta rolando?
    bool game = true;

    // Esconde o cursor
    hideCursor();

    // Loop principal do jogo
    while (game)
    {
        // Checa a entrada do usuario
        getInput();

        // Checa a colisao com a maca
        appleCheck();

        // Move a cabeça da snake
        moveSnakeHead();

        // Atualiza a posicao da cauda
        storeTailPos();

        // Desenha a cabeca da cobra no tabuleiro
        drawSnakeHeadOnBoardDirectional();

        // Desenha a cauda no tabuleiro
        drawTailOnBoard();

        // Adiciona a maca
        board[apple.xPos][apple.yPos] = ACHAR;

        // Desenha o tabuleiro + cobra + cauda
        gotoxy(0, 0);
        drawBoard();
        fflush(stdout);

        // Apaga a cauda
        eraseTail();

        // Checa as colisoes
        game = collisionCheck() && !wallCollisionCheck();

        // Cochilo
        usleep((NAPTIME - (snakeLength * 2 > NAPTIME - 10 ? NAPTIME - 10 : snakeLength * 2)) * 1000);
    }

    drawGameOver();
    fflush(stdout);
    usleep(3000 * 1000);

    showCursor();
    setColor(COR_PADRAO);

    return 0;
}

void initBoard(void)
{
    for (int i = 0; i < HEIGHT; i++)
    {
        for (int j = 0; j < WIDTH; j++)
        {
            board[j][i] = BCHAR;
        }
    }
}

void drawBoard(void)
{
    // Borda de cima
    setColor(COR_ROXO);
    for (int i = 0; i < WIDTH + 2; i++)
    {
        putchar(BORDER);
    }
    putchar('\n');
    setColor(COR_PADRAO);

    // Desenha na tela
    for (int i = 0; i < HEIGHT; i++)
    {
        for (int j = 0; j < WIDTH + 1; j++)
        {
            // Se for o primeiro da linha
            if (j == 0)
            {
                setColor(COR_ROXO);
                putchar(BORDER);
                setColor(COR_PADRAO);
            }

            // Se for o ultimo da linha
            if (j == WIDTH)
            {
                setColor(COR_ROXO);
                putchar(BORDER);
                setColor(COR_PADRAO);
                break;
            }

            // Checa se faz parte da cauda
            bool isTail = false;

            for (int k = 0; k < snakeLength; k++)
            {
                if (tail[k].xPos == j && tail[k].yPos == i)
                {
                    isTail = true;
                }
            }

            // E uma maca?
            if (apple.xPos == j && apple.yPos == i)
            {
                setColor(COR_VERMELHO);
                putchar(board[j][i]);
                setColor(COR_PADRAO);
            }
            else if (!isTail)
            {
                putchar(board[j][i]);
            }
            else
            {
                setColor(COR_AMARELO);
                putchar(board[j][i]);
                setColor(COR_PADRAO);
            }
        }
        putchar('\n');
    }

    // Borda de baixo
    setColor(COR_ROXO);
    for (int i = 0; i < WIDTH + 2; i++)
    {
        putchar(BORDER);
    }
    setColor(COR_PADRAO);
    putchar('\n');
}

void drawStart(void)
{
    char *title = "SNAKE";
    char *subtitle = "PRESS ANY KEY TO START";

    int titleLen = strlen(title);
    int subtitleLen = strlen(subtitle);

    snakeLength = titleLen + subtitleLen;

    initBoard();

    int start = WIDTH / 2 - (titleLen / 2);
    int start2 = WIDTH / 2 - (subtitleLen / 2);

    for (int i = 0; i < titleLen; i++)
    {
        board[start + i][HEIGHT / 4] = title[i];
        tail[i].xPos = start + i;
        tail[i].yPos = HEIGHT / 4;
    }

    for (int i = 0; i < subtitleLen; i++)
    {
        board[start2 + i][HEIGHT / 4 + 2] = subtitle[i];
        tail[i + titleLen].xPos = start2 + i;
        tail[i + titleLen].yPos = HEIGHT / 4 + 2;
    }

    gotoxy(0, 0);
    drawBoard();
    fflush(stdout);

    snakeLength = INITIAL_SNAKE_LENGTH;
}

void initSnake(void)
{
    snake.xPos = 5;
    snake.yPos = 6;
}

void moveSnakeHead(void)
{
    snake.localDirection = direction;

    switch (direction)
    {
        case UP:
            snake.yPos--;
            break;

        case DOWN:
            snake.yPos++;
            break;

        case LEFT:
            snake.xPos--;
            break;

        case RIGHT:
            snake.xPos++;
            break;
    }
}

void drawGameOver(void)
{
    char *title = "GAME";
    char *subtitle = "OVER";

    int titleLen = strlen(title);
    int subtitleLen = strlen(subtitle);

    snakeLength = titleLen + subtitleLen;

    initBoard();

    int start = WIDTH / 2 - (titleLen / 2);
    int start2 = WIDTH / 2 - (subtitleLen / 2);

    for (int i = 0; i < titleLen; i++)
    {
        board[start + i][HEIGHT / 4] = title[i];
        tail[i].xPos = start + i;
        tail[i].yPos = HEIGHT / 4;
    }

    for (int i = 0; i < subtitleLen; i++)
    {
        board[start2 + i][HEIGHT / 4 + 2] = subtitle[i];
        tail[i + titleLen].xPos = start2 + i;
        tail[i + titleLen].yPos = HEIGHT / 4 + 2;
    }

    gotoxy(0, 0);
    drawBoard();
}

void drawSnakeHeadOnBoard(void)
{
    board[snake.xPos][snake.yPos] = SCHAR;
}

void drawSnakeHeadOnBoardDirectional(void)
{
    switch (direction)
    {
        case UP:
            board[snake.xPos][snake.yPos] = SCHARUP;
            break;
        case DOWN:
            board[snake.xPos][snake.yPos] = SCHARDOWN;
            break;
        case LEFT:
            board[snake.xPos][snake.yPos] = SCHARLEFT;
            break;
        case RIGHT:
            board[snake.xPos][snake.yPos] = SCHARRIGHT;
            break;
    }

    board[snake.xPos][snake.yPos] = SCHAR;
}

void storeTailPos(void)
{
    for (int i = snakeLength; i >= 1; i--)
    {
        tail[i] = tail[i-1];
    }

    tail[0] = snake;
}

void eraseTail(void)
{
    for (int i = 0; i < snakeLength; i++)
    {
        board[tail[i].xPos][tail[i].yPos] = BCHAR;
    }
}

void drawTailOnBoard(void)
{
    for (int i = 0; i < snakeLength; i++)
    {
        board[tail[i].xPos][tail[i].yPos] = SCHAR;

        switch (tail[i].localDirection)
        {
            case UP:
                board[tail[i].xPos][tail[i].yPos] = SCHARUP;
                break;
            case DOWN:
                board[tail[i].xPos][tail[i].yPos] = SCHARDOWN;
                break;
            case LEFT:
                board[tail[i].xPos][tail[i].yPos] = SCHARLEFT;
                break;
            case RIGHT:
                board[tail[i].xPos][tail[i].yPos] = SCHARRIGHT;
                break;
        }
    }
}

//função que gera a pos da maça

void generateApple(void)
{
    int x = rand() % (WIDTH);
    int y = rand() % (HEIGHT);

    apple.xPos = x;
    apple.yPos = y;
}

// função que determina que a cobra pegou a maça e incrementa 1 "^"

void appleCheck(void)
{
    if (snake.xPos == apple.xPos && snake.yPos == apple.yPos)
    {
        snakeLength++;
        generateApple();
    }
}

//checa colisão com a própria caude

bool collisionCheck(void)
{
    for (int i = 1; i < snakeLength; i++)
    {
        if (snake.xPos == tail[i].xPos && snake.yPos == tail[i].yPos)
        {
            return false;
        }

    }
    return true;
}

//colisão com a parede

bool wallCollisionCheck(void)
{

    if(snake.xPos == 0 || snake.xPos == WIDTH - 1 || snake.yPos == 0 || snake.yPos == HEIGHT - 1)
    {
        return true;
    }
    return false;
}

void getInput(void)
{
    unsigned char ch;

    // read() nao bloqueia (VMIN=0/VTIME=0): retorna 0 se nao tem tecla nenhuma
    if (read(STDIN_FILENO, &ch, 1) != 1)
        return;

    // Setas no Linux chegam como sequencia de 3 bytes: ESC '[' letra
    if (ch == 27)
    {
        unsigned char seq[2];
        if (read(STDIN_FILENO, &seq[0], 1) != 1) return;
        if (read(STDIN_FILENO, &seq[1], 1) != 1) return;

        if (seq[0] == '[')
        {
            switch (seq[1])
            {
                case 'A': // seta cima
                    if (direction != DOWN)
                        direction = UP;
                break;

                case 'B': // seta baixo
                    if (direction != UP)
                        direction = DOWN;
                break;

                case 'D': // seta esquerda
                    if (direction != RIGHT)
                        direction = LEFT;
                break;

                case 'C': // seta direita
                    if (direction != LEFT)
                        direction = RIGHT;
                break;
            }
        }
    }
}
