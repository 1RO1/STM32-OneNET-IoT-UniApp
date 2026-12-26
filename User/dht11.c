#include "main.h"
#include "tim.h"
#include "gpio.h"
#include "dht11.h"

static void DHT11_Delay_us(uint16_t us)
{

    __HAL_TIM_SET_COUNTER(DHT11_TIMER, 0);

    while (__HAL_TIM_GET_COUNTER(DHT11_TIMER) < us);
}

static int DHT11_WaitLevel(GPIO_PinState level, uint16_t timeout_us)
{

    uint16_t start = (uint16_t)__HAL_TIM_GET_COUNTER(DHT11_TIMER);
    while (HAL_GPIO_ReadPin(DHT11_GPIO_PORT, DHT11_GPIO_PIN) != level)
    {
        uint16_t now = (uint16_t)__HAL_TIM_GET_COUNTER(DHT11_TIMER);
        if ((uint16_t)(now - start) > timeout_us)
        {
            return 0;
        }
    }
    return 1;
}

static void DHT11_Set_Pin_Output(void)
{
    GPIO_InitTypeDef GPIO_InitStruct = {0};
    GPIO_InitStruct.Pin = DHT11_GPIO_PIN;
    GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
    GPIO_InitStruct.Pull = GPIO_NOPULL;
    GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_HIGH;
    HAL_GPIO_Init(DHT11_GPIO_PORT, &GPIO_InitStruct);
}

static void DHT11_Set_Pin_Input(void)
{
    GPIO_InitTypeDef GPIO_InitStruct = {0};
    GPIO_InitStruct.Pin = DHT11_GPIO_PIN;
    GPIO_InitStruct.Mode = GPIO_MODE_INPUT;
    GPIO_InitStruct.Pull = GPIO_PULLUP;
    HAL_GPIO_Init(DHT11_GPIO_PORT, &GPIO_InitStruct);
}

static void DHT11_Start(void)
{

    DHT11_Set_Pin_Output();
    HAL_GPIO_WritePin(DHT11_GPIO_PORT, DHT11_GPIO_PIN, GPIO_PIN_RESET);
    HAL_Delay(20);
    HAL_GPIO_WritePin(DHT11_GPIO_PORT, DHT11_GPIO_PIN, GPIO_PIN_SET);
    DHT11_Delay_us(30);
}

static uint8_t DHT11_Read_Byte(void)
{
    uint8_t i, byte = 0;
    for (i = 0; i < 8; i++)
    {

        if (!DHT11_WaitLevel(GPIO_PIN_SET, 200))
        {
            return 0xFF;
        }

        DHT11_Delay_us(40);
        if (HAL_GPIO_ReadPin(DHT11_GPIO_PORT, DHT11_GPIO_PIN) == GPIO_PIN_SET)
        {
            byte |= (1 << (7 - i));

            DHT11_WaitLevel(GPIO_PIN_RESET, 100);
        }

    }
    return byte;
}

uint8_t DHT11_Read(float *temperature, float *humidity)
{
    uint8_t buf[5] = {0};
    uint8_t i;
    uint8_t err = 1;

    DHT11_Start();

    __disable_irq();

    DHT11_Set_Pin_Input();

    if (!DHT11_WaitLevel(GPIO_PIN_RESET, 100)) goto done;
    if (!DHT11_WaitLevel(GPIO_PIN_SET, 200))   goto done;
    if (!DHT11_WaitLevel(GPIO_PIN_RESET, 200)) goto done;

    for (i = 0; i < 5; i++)
    {
        buf[i] = DHT11_Read_Byte();
    }

    if (buf[4] == (uint8_t)(buf[0] + buf[1] + buf[2] + buf[3]))
    {
        *humidity    = (float)buf[0];
        *temperature = (float)buf[2];
        err = 0;
    }
    else
    {
        err = 2;
    }

done:
    __enable_irq();
    return err;
}
