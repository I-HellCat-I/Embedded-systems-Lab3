# Отчёт по лабораторной работе №3

**Вариант:** №2. Реализация игры “Тетрис” на FreeRTOS

**Выполнил:** Лобов Максим Павлович
**Группа:** P3312
**Дата:** 22.01.2026

---

### 1. Введение

В данной лабораторной работе реализована игра “Тетрис” на микроконтроллере STM32F427VITx с использованием операционной системы реального времени FreeRTOS. Игра отображается на графическом OLED-дисплее 128x64 и управляется через матричную клавиатуру 4x3. Для звуковых эффектов используется электромагнитный излучатель (буззер).

Основная цель работы — демонстрация использования примитивов синхронизации FreeRTOS для организации многозадачной системы реального времени.

### 2. Архитектура системы

Система построена на основе FreeRTOS и использует архитектуру с тремя основными задачами:

*   **KeyboardTask** — опрос клавиатуры и отправка кодов нажатий.
*   **GameTask** — обработка игровой логики, перемещение фигур, подсчет очков.
*   **DisplayTask** — отрисовка состояния игры на OLED дисплее.

Задачи взаимодействуют через примитивы синхронизации FreeRTOS: очереди (Queue) и мьютексы (Mutex).

```mermaid
sequenceDiagram
    autonumber
    
    participant SysTick
    participant Scheduler
    participant KeyboardTask
    participant key_queue
    participant GameTask
    participant game_mutex
    participant DisplayTask
    participant display_mutex

    %% ИНИЦИАЛИЗАЦИЯ
    rect rgb(255, 255, 240)
    note right of Scheduler: Инициализация системы
    Scheduler->>+KeyboardTask: xTaskCreate(Keyboard)
    Scheduler->>+GameTask: xTaskCreate(Game)
    Scheduler->>+DisplayTask: xTaskCreate(Display)
    Scheduler->>Scheduler: vTaskStartScheduler()
    end

    %% ОСНОВНОЙ ЦИКЛ
    rect rgb(240, 255, 240)
    note right of Scheduler: Основной цикл работы

    %% ПРЕРЫВАНИЕ И ПЕРЕКЛЮЧЕНИЕ
    SysTick->>Scheduler: SysTick_IRQ (1ms)
    note over Scheduler: Context Switch
    
    %% ЗАДАЧА КЛАВИАТУРЫ
    Scheduler->>+KeyboardTask: Wake up
    KeyboardTask->>KeyboardTask: Get_KeyCode()
    
    %% Работа с очередью (синий цвет как на картинке)
    rect rgb(240, 248, 255)
    KeyboardTask->>key_queue: xQueueSend(key_code)
    end
    
    %% Работа с мьютексом для ускорения (желтый)
    rect rgb(255, 250, 205)
    KeyboardTask->>game_mutex: xSemaphoreTake()
    KeyboardTask->>game_mutex: xSemaphoreGive()
    end

    %% Задержка (фиолетовый)
    KeyboardTask->>Scheduler: vTaskDelay(20ms)
    deactivate KeyboardTask

    %% ЗАДАЧА ИГРЫ
    note over Scheduler: Context Switch
    Scheduler->>+GameTask: Wake up
    
    rect rgb(240, 248, 255)
    GameTask->>key_queue: xQueueReceive()
    end
    
    rect rgb(255, 250, 205)
    GameTask->>game_mutex: xSemaphoreTake()
    GameTask->>GameTask: Tetris_MovePiece() / Update()
    GameTask->>game_mutex: xSemaphoreGive()
    end
    
    GameTask->>Scheduler: vTaskDelay(10ms)
    deactivate GameTask

    %% ЗАДАЧА ДИСПЛЕЯ
    note over Scheduler: Context Switch
    Scheduler->>+DisplayTask: Wake up
    
    rect rgb(255, 250, 205)
    note right of DisplayTask: Двойной захват (чтение данных + доступ к I2C)
    DisplayTask->>game_mutex: xSemaphoreTake()
    DisplayTask->>display_mutex: xSemaphoreTake()
    
    DisplayTask->>DisplayTask: Tetris_Draw()
    DisplayTask->>DisplayTask: oled_UpdateScreen()
    
    DisplayTask->>display_mutex: xSemaphoreGive()
    DisplayTask->>game_mutex: xSemaphoreGive()
    end
    
    DisplayTask->>Scheduler: vTaskDelay(40ms)
    deactivate DisplayTask
    end
```

### 3. Используемые примитивы FreeRTOS

#### 3.1. Задачи (Tasks)

В проекте создано 3 задачи с различными приоритетами:

| Задача | Приоритет | Период | Назначение |
| :--- | :--- | :--- | :--- |
| **GameTask** | 3 (High) | 10 мс | Обработка команд, игровая физика (гравитация), удаление линий. |
| **KeyboardTask** | 2 (Medium) | 20 мс | Опрос матрицы клавиатуры, дебаунс, отправка кодов в очередь. |
| **DisplayTask** | 1 (Low) | 40 мс | Отрисовка игрового поля и интерфейса на OLED (FPS ~25). |

##### 3.1.1. Создание задач

Задачи создаются в функции `main()` перед запуском планировщика:

```c
// FreeRTOS Task Creation
xTaskCreate(vKeyboardTask, "Keyboard", 128, NULL, 2, NULL);
xTaskCreate(vGameTask, "Game", 512, NULL, 3, NULL);
xTaskCreate(vDisplayTask, "Display", 512, NULL, 1, NULL);

// Start scheduler
vTaskStartScheduler();
```

#### 3.2. Очереди (Queues)

Очереди используются для асинхронной передачи данных (кодов клавиш) между задачей опроса клавиатуры и игровой логикой.

##### 3.2.1. Создание и использование

```c
// Создание очереди на 10 элементов типа uint8_t
key_queue = xQueueCreate(10, sizeof(uint8_t));

// Отправка (KeyboardTask)
xQueueSend(key_queue, &code, 0);

// Получение (GameTask)
if (xQueueReceive(key_queue, &key_code, 0) == pdTRUE) { ... }
```

#### 3.3. Мьютексы (Mutexes)

Мьютексы используются для защиты общих ресурсов от одновременного доступа и состояния гонки (Race Condition).

*   `game_mutex`: Защищает глобальную структуру игры `TetrisGame` (поле, счет, фигура).
*   `display_mutex`: Защищает доступ к шине I2C для OLED дисплея.

```c
game_mutex = xSemaphoreCreateMutex();
display_mutex = xSemaphoreCreateMutex();
```

### 4. Логика синхронизации

#### 4.1. Сценарий 1: Обработка нажатия клавиши

1.  **KeyboardTask** опрашивает матрицу клавиатуры.
2.  При обнаружении нажатия (или удержания для ускорения) код клавиши отправляется в `key_queue`.
3.  **KeyboardTask** засыпает на 20 мс (`vTaskDelay`).

#### 4.2. Сценарий 2: Игровая логика (GameTask)

1.  Задача проверяет очередь `key_queue`.
2.  Если есть команда:
    *   Захватывает `game_mutex`.
    *   Выполняет действие (Move, Rotate, Drop).
    *   Освобождает `game_mutex`.
3.  Раз в квант времени (гравитация):
    *   Захватывает `game_mutex`.
    *   Вызывает `Tetris_Update` (падение фигуры, проверка линий).
    *   Освобождает `game_mutex`.

#### 4.3. Сценарий 3: Отрисовка (DisplayTask)

1.  **DisplayTask** просыпается каждые 40 мс.
2.  Захватывает `game_mutex` (чтобы состояние поля не изменилось во время чтения).
3.  Захватывает `display_mutex` (для эксклюзивного доступа к I2C).
4.  Вызывает `Tetris_Draw` и `oled_UpdateScreen`.
5.  Освобождает оба мьютекса.

Такой порядок захвата (`game_mutex` -> `display_mutex`) гарантирует отсутствие взаимных блокировок (Deadlocks).

### 5. Аппаратные особенности реализации

1.  **Поворот координат**:
    *   Из-за соотношения сторон дисплея 128x64 игра "повернута" на 90 градусов.
    *   Длинная сторона (128px) используется как вертикаль стакана.
    *   Размер блока увеличен до 6x6 пикселей для лучшей видимости.
2.  **Управление звуком**:
    *   Используется таймер **TIM1** (вывод PE9).
    *   Реализовано программное включение выхода `MOE` (Main Output Enable).
    *   Звук генерируется только при сжигании линий или Game Over.
3.  **Клавиатура**:
    *   Используется расширитель портов PCA9538.
    *   Реализована оптимизированная инициализация (`Keyboard_Init`), чтобы не перегружать шину I2C.

### 6. Временные характеристики

*   **KeyboardTask**: 50 Гц (T=20мс). Обеспечивает быстрый отклик.
*   **GameTask**: Работает максимально быстро по событиям, задержка цикла 10мс.
*   **DisplayTask**: 25 Гц (T=40мс). Достаточно для плавности анимации Тетриса.

### 7. Вывод

В ходе работы была реализована игра "Тетрис" на базе RTOS.
Система демонстрирует эффективное разделение ответственности:
*   **KeyboardTask** не знает о правилах игры, только поставляет сырые данные.
*   **GameTask** занимается только математикой игры, не отвлекаясь на отрисовку.
*   **DisplayTask** просто визуализирует текущее состояние, не блокируя логику.

Использование мьютексов обеспечило целостность данных (фигура не может сдвинуться посередине процесса отрисовки), а очереди позволили буферизировать быстрые нажатия клавиш.
