/* USER CODE BEGIN Header */
/**
  * Вариант 2. Тетрис на FreeRTOS.
  * Плата: SDK-1.1MC.427
  */
/* USER CODE END Header */
#include "main.h"
#include "cmsis_os.h"
#include "i2c.h"
#include "tim.h"
#include "usart.h"
#include "gpio.h"

/* USER CODE BEGIN Includes */
#include <stdio.h>
#include "oled.h"
#include "sdk_uart.h"
#include "kb.h"
#include "tetris.h"
#include "buzzer.h"
#include "FreeRTOS.h"
#include "task.h"
#include "queue.h"
#include "semphr.h"
/* USER CODE END Includes */

/* USER CODE BEGIN PV */
// Глобальная структура игры
static TetrisGame tetris_game;

// Очереди и семафоры
static QueueHandle_t key_queue = NULL;
static SemaphoreHandle_t display_mutex = NULL;
static SemaphoreHandle_t game_mutex = NULL;

// Управление звуком
static uint32_t sound_off_time = 0;
/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
void MX_FREERTOS_Init(void);
/* USER CODE BEGIN PFP */
uint8_t Get_KeyCode(void);
void vKeyboardTask(void *pvParameters);
void vGameTask(void *pvParameters);
void vDisplayTask(void *pvParameters);
/* USER CODE END PFP */

int main(void)
{
  HAL_Init();
  SystemClock_Config(); // Настраиваем 168 МГц

  MX_GPIO_Init();
  MX_I2C1_Init();
  MX_USART6_UART_Init();
  MX_TIM1_Init(); // ВАЖНО: TIM1 для буззера на PE9

  /* USER CODE BEGIN 2 */
  oled_Init();
  oled_Fill(Black);
  oled_UpdateScreen();
  UART_Transmit((uint8_t*)"Tetris OS Started\r\n");

  Tetris_Init(&tetris_game);

  Buzzer_Init();
  Buzzer_Set_Volume(BUZZER_VOLUME_MUTE);

  Keyboard_Init();

  // RTOS объекты
  key_queue = xQueueCreate(10, sizeof(uint8_t));
  display_mutex = xSemaphoreCreateMutex();
  game_mutex = xSemaphoreCreateMutex();

  // Создание задач
  // Увеличим стек для Game и Display, чтобы не было переполнения
  xTaskCreate(vKeyboardTask, "Keyboard", 128, NULL, 2, NULL);
  xTaskCreate(vGameTask, "Game", 512, NULL, 3, NULL);
  xTaskCreate(vDisplayTask, "Display", 512, NULL, 1, NULL);

  // Запуск планировщика
  vTaskStartScheduler();
  /* USER CODE END 2 */

  /* Infinite loop */
  while (1) {}
}

/**
  * Конфигурация на 168 МГц для плавной игры
  */
void SystemClock_Config(void)
{
  RCC_OscInitTypeDef RCC_OscInitStruct = {0};
  RCC_ClkInitTypeDef RCC_ClkInitStruct = {0};

  __HAL_RCC_PWR_CLK_ENABLE();
  __HAL_PWR_VOLTAGESCALING_CONFIG(PWR_REGULATOR_VOLTAGE_SCALE1);

  RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSI;
  RCC_OscInitStruct.HSIState = RCC_HSI_ON;
  RCC_OscInitStruct.HSICalibrationValue = RCC_HSICALIBRATION_DEFAULT;
  RCC_OscInitStruct.PLL.PLLState = RCC_PLL_ON;
  RCC_OscInitStruct.PLL.PLLSource = RCC_PLLSOURCE_HSI;
  RCC_OscInitStruct.PLL.PLLM = 16;
  RCC_OscInitStruct.PLL.PLLN = 336;
  RCC_OscInitStruct.PLL.PLLP = RCC_PLLP_DIV2;
  RCC_OscInitStruct.PLL.PLLQ = 7;
  if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK) { Error_Handler(); }

  RCC_ClkInitStruct.ClockType = RCC_CLOCKTYPE_HCLK|RCC_CLOCKTYPE_SYSCLK
                              |RCC_CLOCKTYPE_PCLK1|RCC_CLOCKTYPE_PCLK2;
  RCC_ClkInitStruct.SYSCLKSource = RCC_SYSCLKSOURCE_PLLCLK;
  RCC_ClkInitStruct.AHBCLKDivider = RCC_SYSCLK_DIV1;
  RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV4;
  RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV2;

  if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_5) != HAL_OK) { Error_Handler(); }
}


// ЗАДАЧА 1: Опрос клавиатуры
void vKeyboardTask(void *pvParameters)
{
  uint8_t old_code = 0xFF;
  uint8_t code;
  uint32_t last_send_time = 0;

  for(;;) {
    code = Get_KeyCode();

    uint32_t current_time = xTaskGetTickCount() * portTICK_PERIOD_MS;

    if (code == 0xFF) {
      old_code = 0xFF;
      // Если кнопка отпущена, выключаем быстрое падение
      if (xSemaphoreTake(game_mutex, 10) == pdTRUE) {
        tetris_game.fast_drop = false;
        xSemaphoreGive(game_mutex);
      }
    } else {
      if (code != old_code) {
        // Новое нажатие
        xQueueSend(key_queue, &code, 0);
        old_code = code;
        last_send_time = current_time;
      } else {
        // Удержание кнопки
        // Код 7 (кнопка '8' на клавиатуре) - это ВНИЗ. Ускоряем падение.
        if (code == 7) {
          if (xSemaphoreTake(game_mutex, 10) == pdTRUE) {
            tetris_game.fast_drop = true;
            xSemaphoreGive(game_mutex);
          }
        }
      }
    }
    vTaskDelay(20);
  }
}

// ЗАДАЧА 2: Логика игры
void vGameTask(void *pvParameters)
{
  uint8_t key_code;

  for(;;) {
    // Обработка очереди ввода
    if (xQueueReceive(key_queue, &key_code, 0) == pdTRUE) {
      if (xSemaphoreTake(game_mutex, portMAX_DELAY) == pdTRUE) {
        // Маппинг для SDK-1.1M (4x3):
        // 7(0) 8(1) 9(2)
        // 4(3) 5(4) 6(5)
        // 1(6) 2(7) 3(8)
        // <(9) 0(10) >(11)

    	 if (!tetris_game.game_over) {
          switch (key_code) {
            // Кнопка 2 -> Влево
            case 1: 
              Tetris_MovePiece(&tetris_game, -1, 0);
              break;
              
            // Кнопка 8 -> Вправо
            case 7: 
              Tetris_MovePiece(&tetris_game, 1, 0);
              break;
              
            // Кнопка 6 -> Ускорение падения
            case 5: 
              Tetris_DropPiece(&tetris_game);
              break;
              
            // Кнопка 5 (центр) -> Поворот
            case 4: 
              Tetris_RotatePiece(&tetris_game);
              break;
              
            // Кнопка 0 -> Пауза
            case 10: 
              tetris_game.paused = !tetris_game.paused;
              break;
          }
        } else {
          // Рестарт любой кнопкой
          Tetris_Init(&tetris_game);
        }
        xSemaphoreGive(game_mutex);
      }
    }

    // Обновление состояния игры (гравитация)
    if (xSemaphoreTake(game_mutex, 10) == pdTRUE) {
      uint32_t lines_before = tetris_game.lines_cleared;
      Tetris_Update(&tetris_game);

      // Звук если сгорела линия
      if (tetris_game.lines_cleared > lines_before) {
        // Просто ставим время, когда выключить звук
        sound_off_time = xTaskGetTickCount() + 150;
      }

      // Звук если случился Game Over
      if (tetris_game.game_over) {
         sound_off_time = xTaskGetTickCount() + 500; // Звук на 1 секунду
      }
      xSemaphoreGive(game_mutex);
    }

    // Управление звуком (простой таймер)
    if (sound_off_time > 0 && xTaskGetTickCount() >= sound_off_time) {
      Buzzer_Set_Volume(BUZZER_VOLUME_MUTE);
      sound_off_time = 0;
    }

    vTaskDelay(10);
  }
}

// ЗАДАЧА 3: Отрисовка
void vDisplayTask(void *pvParameters)
{
  for(;;) {
    if (xSemaphoreTake(game_mutex, portMAX_DELAY) == pdTRUE) {
      if (xSemaphoreTake(display_mutex, portMAX_DELAY) == pdTRUE) {
        Tetris_Draw(&tetris_game);
        oled_UpdateScreen();
        xSemaphoreGive(display_mutex);
      }
      xSemaphoreGive(game_mutex);
    }
    vTaskDelay(40); // ~25 FPS
  }
}

// Заглушка для автогенерируемого кода FreeRTOS, если он есть
void MX_FREERTOS_Init(void) {}

void Error_Handler(void) {
  __disable_irq();
  while (1) {}
}
