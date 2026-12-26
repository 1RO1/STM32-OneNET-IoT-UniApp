#ifndef __USER_ESP8266_H
#define __USER_ESP8266_H

#include <stdint.h>
#include <stddef.h>

void    ESP_Uart_Init(void);
void    ESP_FlushRx(void);

void    ESP_PollEvents(void);
uint8_t ESP_EventGet(char *out, uint16_t maxlen);

uint8_t ESP_SendAt(const char *at, uint32_t ms);
uint8_t ESP_JoinWiFi(const char *ssid, const char *pwd);
uint8_t ESP_MqttLogin(const char *clientId, const char *user,
                      const char *pass, const char *host, uint16_t port);
uint8_t ESP_MqttSubscribe(const char *topic, uint8_t qos);
uint8_t ESP_MqttPublish(const char *topic, const char *payload, uint16_t len);

#endif
