#include "buzzer.h"
#include "tim.h"

// Исправленный драйвер для TIM1

void Buzzer_Init (void) {
    HAL_TIM_PWM_Start(&htim1, TIM_CHANNEL_1);
    // Включаем главный выход для Advanced Timer
    __HAL_TIM_MOE_ENABLE(&htim1);
}

void Buzzer_Set_Freq (uint16_t freq) {
    if (freq == 0) return;

    // ARR = (1MHz / Freq) - 1
    uint32_t arr = (1000000 / freq) - 1;
    uint32_t ccr = arr / 2;

    __HAL_TIM_SET_AUTORELOAD(&htim1, arr);
    __HAL_TIM_SET_COMPARE(&htim1, TIM_CHANNEL_1, ccr);
}

void Buzzer_Set_Volume (uint16_t volume) {
    if (volume > 0) {
        __HAL_TIM_MOE_ENABLE(&htim1);
        uint32_t arr = __HAL_TIM_GET_AUTORELOAD(&htim1);
        __HAL_TIM_SET_COMPARE(&htim1, TIM_CHANNEL_1, arr / 2);
    } else {
        __HAL_TIM_SET_COMPARE(&htim1, TIM_CHANNEL_1, 0);
    }
}

void Buzzer_Play (uint32_t* melody, uint32_t* delays, uint16_t len) {
    // В FreeRTOS нельзя использовать HAL_Delay (блокада),
}
