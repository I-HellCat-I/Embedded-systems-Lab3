#include "tetris.h"
#include "oled.h"
#include "buzzer.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

// Формы фигур (4x4 матрица, каждая ротация = массив из 16 элементов)
static const uint8_t piece_shapes[7][4][16] = {
    // I - палка
    {
        {0,0,0,0, 1,1,1,1, 0,0,0,0, 0,0,0,0},  // горизонтально
        {0,0,1,0, 0,0,1,0, 0,0,1,0, 0,0,1,0},  // вертикально
        {0,0,0,0, 0,0,0,0, 1,1,1,1, 0,0,0,0},  // горизонтально (смещено)
        {0,1,0,0, 0,1,0,0, 0,1,0,0, 0,1,0,0}   // вертикально (смещено)
    },
    // O - квадрат
    {
        {0,1,1,0, 0,1,1,0, 0,0,0,0, 0,0,0,0},
        {0,1,1,0, 0,1,1,0, 0,0,0,0, 0,0,0,0},
        {0,1,1,0, 0,1,1,0, 0,0,0,0, 0,0,0,0},
        {0,1,1,0, 0,1,1,0, 0,0,0,0, 0,0,0,0}
    },
    // T - буква T
    {
        {0,1,0,0, 1,1,1,0, 0,0,0,0, 0,0,0,0},
        {0,1,0,0, 0,1,1,0, 0,1,0,0, 0,0,0,0},
        {0,0,0,0, 1,1,1,0, 0,1,0,0, 0,0,0,0},
        {0,1,0,0, 1,1,0,0, 0,1,0,0, 0,0,0,0}
    },
    // S - зигзаг
    {
        {0,1,1,0, 1,1,0,0, 0,0,0,0, 0,0,0,0},
        {0,1,0,0, 0,1,1,0, 0,0,1,0, 0,0,0,0},
        {0,0,0,0, 0,1,1,0, 1,1,0,0, 0,0,0,0},
        {1,0,0,0, 1,1,0,0, 0,1,0,0, 0,0,0,0}
    },
    // Z - зигзаг (обратный)
    {
        {1,1,0,0, 0,1,1,0, 0,0,0,0, 0,0,0,0},
        {0,0,1,0, 0,1,1,0, 0,1,0,0, 0,0,0,0},
        {0,0,0,0, 1,1,0,0, 0,1,1,0, 0,0,0,0},
        {0,1,0,0, 1,1,0,0, 1,0,0,0, 0,0,0,0}
    },
    // J - буква J
    {
        {1,0,0,0, 1,1,1,0, 0,0,0,0, 0,0,0,0},
        {0,1,1,0, 0,1,0,0, 0,1,0,0, 0,0,0,0},
        {0,0,0,0, 1,1,1,0, 0,0,1,0, 0,0,0,0},
        {0,1,0,0, 0,1,0,0, 1,1,0,0, 0,0,0,0}
    },
    // L - буква L
    {
        {0,0,1,0, 1,1,1,0, 0,0,0,0, 0,0,0,0},
        {0,1,0,0, 0,1,0,0, 0,1,1,0, 0,0,0,0},
        {0,0,0,0, 1,1,1,0, 1,0,0,0, 0,0,0,0},
        {1,1,0,0, 0,1,0,0, 0,1,0,0, 0,0,0,0}
    }
};

void Tetris_Init(TetrisGame* game) {
    memset(game, 0, sizeof(TetrisGame));
    game->current_piece.type = TETRIS_NONE;
    game->next_piece.type = TETRIS_NONE;
    game->last_drop_time = HAL_GetTick();
    Tetris_NewPiece(game);
}

void Tetris_NewPiece(TetrisGame* game) {
    // Переместить следующую фигуру в текущую
    game->current_piece = game->next_piece;
    
    // Создать новую случайную фигуру
    TetrisPieceType new_type = (TetrisPieceType)(rand() % 7);
    game->next_piece.type = new_type;
    game->next_piece.x = BOARD_WIDTH / 2 - 2;
    game->next_piece.y = 0;
    game->next_piece.rotation = 0;
    
    // Если текущая фигура пустая, создать её тоже
    if (game->current_piece.type == TETRIS_NONE) {
        game->current_piece = game->next_piece;
        TetrisPieceType next_new_type = (TetrisPieceType)(rand() % 7);
        game->next_piece.type = next_new_type;
    }
    
    // Проверить коллизию при появлении
    if (Tetris_CheckCollision(game, game->current_piece.x, game->current_piece.y, game->current_piece.rotation)) {
        game->game_over = true;

        // Звук Game Over
        Buzzer_Set_Freq(200); // 200 Гц - низкий звук
        Buzzer_Set_Volume(BUZZER_VOLUME_MAX);
    }
}

bool Tetris_CheckCollision(TetrisGame* game, int8_t x, int8_t y, uint8_t rotation) {
    const uint8_t* shape = Tetris_GetPieceShape(game->current_piece.type, rotation);
    
    for (int py = 0; py < 4; py++) {
        for (int px = 0; px < 4; px++) {
            if (shape[py * 4 + px]) {
                int8_t board_x = x + px;
                int8_t board_y = y + py;
                
                // Проверка границ
                if (board_x < 0 || board_x >= BOARD_WIDTH || board_y >= BOARD_HEIGHT) {
                    return true;
                }
                
                // Проверка столкновения с уже установленными блоками
                if (board_y >= 0 && game->board[board_y][board_x]) {
                    return true;
                }
            }
        }
    }
    return false;
}

bool Tetris_MovePiece(TetrisGame* game, int8_t dx, int8_t dy) {
    if (game->game_over || game->paused) return false;
    
    int8_t new_x = game->current_piece.x + dx;
    int8_t new_y = game->current_piece.y + dy;
    
    if (!Tetris_CheckCollision(game, new_x, new_y, game->current_piece.rotation)) {
        game->current_piece.x = new_x;
        game->current_piece.y = new_y;
        return true;
    }
    return false;
}

bool Tetris_RotatePiece(TetrisGame* game) {
    if (game->game_over || game->paused) return false;
    
    uint8_t new_rotation = (game->current_piece.rotation + 1) % 4;
    
    if (!Tetris_CheckCollision(game, game->current_piece.x, game->current_piece.y, new_rotation)) {
        game->current_piece.rotation = new_rotation;
        return true;
    }
    return false;
}

bool Tetris_RotatePieceCounterClockwise(TetrisGame* game) {
    if (game->game_over || game->paused) return false;
    
    uint8_t new_rotation = (game->current_piece.rotation + 3) % 4; // +3 эквивалентно -1 по модулю 4
    
    if (!Tetris_CheckCollision(game, game->current_piece.x, game->current_piece.y, new_rotation)) {
        game->current_piece.rotation = new_rotation;
        return true;
    }
    return false;
}

bool Tetris_DropPiece(TetrisGame* game) {
    if (game->game_over || game->paused) return false;
    
    return Tetris_MovePiece(game, 0, 1);
}

void Tetris_LockPiece(TetrisGame* game) {
    const uint8_t* shape = Tetris_GetPieceShape(game->current_piece.type, game->current_piece.rotation);
    
    for (int py = 0; py < 4; py++) {
        for (int px = 0; px < 4; px++) {
            if (shape[py * 4 + px]) {
                int8_t board_x = game->current_piece.x + px;
                int8_t board_y = game->current_piece.y + py;
                
                if (board_x >= 0 && board_x < BOARD_WIDTH && 
                    board_y >= 0 && board_y < BOARD_HEIGHT) {
                    game->board[board_y][board_x] = game->current_piece.type + 1;
                }
            }
        }
    }
}

uint8_t Tetris_ClearLines(TetrisGame* game) {
    uint8_t lines_cleared = 0;
    
    for (int y = BOARD_HEIGHT - 1; y >= 0; y--) {
        bool full_line = true;
        for (int x = 0; x < BOARD_WIDTH; x++) {
            if (!game->board[y][x]) {
                full_line = false;
                break;
            }
        }
        
        if (full_line) {
            // Сдвинуть все линии вниз
            for (int move_y = y; move_y > 0; move_y--) {
                for (int x = 0; x < BOARD_WIDTH; x++) {
                    game->board[move_y][x] = game->board[move_y - 1][x];
                }
            }
            // Очистить верхнюю линию
            for (int x = 0; x < BOARD_WIDTH; x++) {
                game->board[0][x] = 0;
            }
            lines_cleared++;
            y++; // Проверить эту же линию снова
        }
    }
    
    if (lines_cleared > 0) {
        // Воспроизвести звук при удалении линий (484 Hz)
        Buzzer_Set_Freq(484);
        Buzzer_Set_Volume(BUZZER_VOLUME_MAX);
        // Звук будет выключен в задаче GameTask через небольшую задержку
    }
    
    game->lines_cleared += lines_cleared;
    game->score += lines_cleared * 100 * (game->level + 1);
    game->level = game->lines_cleared / 10;
    
    return lines_cleared;
}

void Tetris_Update(TetrisGame* game) {
    if (game->game_over || game->paused) return;
    
    // Автоматическое падение фигуры
    uint32_t current_time = HAL_GetTick();
    
    // Инициализация времени при первом вызове
    if (game->last_drop_time == 0) {
        game->last_drop_time = current_time;
    }
    
    uint32_t drop_interval = 100 - (game->level * 50); // Ускоряется с уровнем
    //uint32_t drop_interval = 1000 - (game->level * 50);
    if (drop_interval < 100) drop_interval = 100;
    
    // Если удерживается кнопка вниз, ускоряем падение
    if (game->fast_drop) {
        drop_interval = 50; // Быстрое падение при удержании
    }
    
    if (current_time - game->last_drop_time >= drop_interval) {
        if (!Tetris_DropPiece(game)) {
            // Фигура не может упасть дальше
            Tetris_LockPiece(game);
            Tetris_ClearLines(game);
            Tetris_NewPiece(game);
        }
        game->last_drop_time = current_time;
    }
}

void Tetris_Draw(TetrisGame* game) {
    oled_Fill(Black);
    
    // Гравитация направлена ВПРАВО (вдоль оси X дисплея)
    // Логический Y (0..20) -> Физический X
    // Логический X (0..10) -> Физический Y

    uint8_t board_pixel_len = BOARD_HEIGHT * CELL_SIZE; // Длина стакана (по горизонтали экрана)
    uint8_t board_pixel_wid = BOARD_WIDTH * CELL_SIZE;  // Ширина стакана (по вертикали экрана)

    // Рисуем "дно" и "потолок" стакана (справа)
    oled_DrawVLine(BOARD_Y, BOARD_Y + board_pixel_wid, BOARD_X + board_pixel_len, White);
    oled_DrawVLine(BOARD_Y, BOARD_Y + board_pixel_wid, BOARD_X, White);
    // Рисуем "стенки" (верхнюю и нижнюю на экране)
    oled_DrawHLine(BOARD_X, BOARD_X + board_pixel_len, BOARD_Y, White); // Верхняя стенка
    oled_DrawHLine(BOARD_X, BOARD_X + board_pixel_len, BOARD_Y + board_pixel_wid, White); // Нижняя стенка
    
    // 1. Рисуем установленные блоки
    for (int y = 0; y < BOARD_HEIGHT; y++) {
        for (int x = 0; x < BOARD_WIDTH; x++) {
            if (game->board[y][x]) {
                // ПОВОРОТ КООРДИНАТ
                // Screen X = Logic Y
                // Screen Y = Logic X
                uint8_t px = BOARD_X + y * CELL_SIZE + 1;
                uint8_t py = BOARD_Y + x * CELL_SIZE + 1;

                // Рисуем пустой квадратик для старых блоков
                oled_DrawSquare(px, px + CELL_SIZE - 2, py, py + CELL_SIZE - 2, White);
            }
        }
    }

    // 2. Рисуем текущую фигуру (сплошная заливка)
    if (game->current_piece.type != TETRIS_NONE) {
        const uint8_t* shape = Tetris_GetPieceShape(game->current_piece.type, game->current_piece.rotation);
        
        for (int py = 0; py < 4; py++) {
            for (int px = 0; px < 4; px++) {
                if (shape[py * 4 + px]) {
                    int8_t board_x = game->current_piece.x + px;
                    int8_t board_y = game->current_piece.y + py;

                    if (board_x >= 0 && board_x < BOARD_WIDTH &&
                        board_y >= 0 && board_y < BOARD_HEIGHT) {

                        // ПОВОРОТ КООРДИНАТ
                        uint8_t screen_x = BOARD_X + board_y * CELL_SIZE + 1;
                        uint8_t screen_y = BOARD_Y + board_x * CELL_SIZE + 1;

                        oled_DrawFilledRect(screen_x, screen_x + CELL_SIZE - 2,
                                            screen_y, screen_y + CELL_SIZE - 2, White);
                    }
                }
            }
        }
    }
    
    // Счет рисуем мелко в начале стакана (слева), если есть место, или поверх
    // Но так как места мало, лучше выводить только при Game Over
    if (game->game_over) {
        oled_SetCursor(10, 20);
        oled_WriteString("GAME", Font_11x18, White);
        oled_SetCursor(10, 40);
        oled_WriteString("OVER", Font_11x18, White);

        char buf[16];
        snprintf(buf, sizeof(buf), "%lu", game->score);
        oled_SetCursor(60, 30);
        oled_WriteString(buf, Font_11x18, White);
    }
}

const uint8_t* Tetris_GetPieceShape(TetrisPieceType type, uint8_t rotation) {
    if (type >= TETRIS_NONE) return NULL;
    return (const uint8_t*)piece_shapes[type][rotation];
}

