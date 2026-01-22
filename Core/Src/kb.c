#include "main.h"
#include "pca9538.h"
#include "kb.h"
#include "sdk_uart.h"
#include "usart.h"

#define KBRD_ADDR 0xE2

void Keyboard_Init(void) {
    uint8_t buf;

    // 1. Сбрасываем инверсию полярности
    buf = 0;
    PCA9538_Write_Register(KBRD_ADDR, POLARITY_INVERSION, &buf);

    // 2. Устанавливаем выходной регистр в 0 (чтобы при переключении на выход там был LOW)
    buf = 0;
    PCA9538_Write_Register(KBRD_ADDR, OUTPUT_PORT, &buf);
}

uint8_t Check_Row(uint8_t Nrow) {
    uint8_t Nkey = 0x00;
    HAL_StatusTypeDef ret;
    uint8_t buf;
    uint8_t kbd_in;

    // ВНИМАНИЕ: Set_Keyboard отсюда убрали, чтобы не тормозить опрос!

    // Настраиваем направление портов (Config Register)
    // Nrow содержит 0 для активного ряда (выход) и 1 для остальных (вход)
    buf = Nrow;
    ret = PCA9538_Write_Register(KBRD_ADDR, CONFIG, &buf);
    if(ret != HAL_OK) return 0;

    // Читаем состояние входов
    ret = PCA9538_Read_Inputs(KBRD_ADDR, &buf);
    if(ret != HAL_OK) return 0;

    // Маскируем биты колонок (4, 5, 6)
    kbd_in = buf & 0x70;

    // Если какой-то бит равен 0, значит кнопка нажата (притянула вход к земле активного ряда)
    if(kbd_in != 0x70) {
        if(!(kbd_in & 0x10)) Nkey = 0x04; // Колонка 1
        if(!(kbd_in & 0x20)) Nkey = 0x02; // Колонка 2
        if(!(kbd_in & 0x40)) Nkey = 0x01; // Колонка 3
    }

    return Nkey;
}

uint8_t Get_KeyCode(void)
{
  const uint8_t row_constants[4] = {ROW1, ROW2, ROW3, ROW4};
  for (uint8_t row = 0; row < 4; row++) {
    uint8_t col_code = Check_Row(row_constants[row]);
    if (col_code != 0x00) {
      uint8_t col;
      switch (col_code) {
          case 0x01: col = 2; break;
          case 0x02: col = 1; break;
          case 0x04: col = 0; break;
          default: return 0xFF;
      }
      return (uint8_t)(row * 3 + col);
    }
  }
  return 0xFF;
}
