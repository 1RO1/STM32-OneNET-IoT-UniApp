#ifndef DHT11_H
#define DHT11_H

#include "main.h"
#include "tim.h"

#define DHT11_GPIO_PORT   GPIOA
#define DHT11_GPIO_PIN    GPIO_PIN_1
#define DHT11_TIMER       &htim2

uint8_t DHT11_Read(float *temperature, float *humidity);

#endif
