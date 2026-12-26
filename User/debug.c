#include "main.h"
#include "stm32f1xx.h"
#include "config.h"
#include "debug.h"
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

void DBG_Uart_Init(void)
{
#if (DEBUG_PRINT_ENABLE == 1)
    GPIO_InitTypeDef GPIO_InitStruct = {0};

    __HAL_RCC_GPIOA_CLK_ENABLE();
    __HAL_RCC_USART2_CLK_ENABLE();

    GPIO_InitStruct.Pin       = GPIO_PIN_2;
    GPIO_InitStruct.Mode      = GPIO_MODE_AF_PP;
    GPIO_InitStruct.Speed     = GPIO_SPEED_FREQ_HIGH;
    HAL_GPIO_Init(GPIOA, &GPIO_InitStruct);

    USART2->BRR = 313U;

    USART2->CR1 = USART_CR1_UE | USART_CR1_TE;
#else
    (void)0;
#endif
}

void DBG_Print(const char *str)
{
#if (DEBUG_PRINT_ENABLE == 1)
    while (*str)
    {
        while ((USART2->SR & USART_SR_TXE) == 0) { }

        USART2->DR = (uint8_t)*str++;
    }
#endif
}

int DBG_Printf(const char *fmt, ...)
{
#if (DEBUG_PRINT_ENABLE == 1)
    static char buf[512];

    va_list ap;
    int n;
    va_start(ap, fmt);
    n = vsnprintf(buf, sizeof(buf), fmt, ap);
    va_end(ap);
    if (n > 0)
        DBG_Print(buf);
    return n;
#else
    (void)fmt;
    return 0;
#endif
}
