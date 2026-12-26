#include "main.h"
#include "stm32f1xx.h"
#include "esp8266.h"
#include "debug.h"
#include <string.h>
#include <stdio.h>

#define ESP_RING_SZ    1024
#define ESP_RING_MASK  (ESP_RING_SZ - 1)
static volatile uint8_t  esp_ring[ESP_RING_SZ];

static volatile uint16_t esp_rd = 0;
static volatile uint16_t esp_wr = 0;

#define ESP_LINE_SZ  420
static char     esp_acc[ESP_LINE_SZ];
static uint16_t esp_acc_len = 0;

#define ESP_MBOX_N   3
static char     esp_mbox[ESP_MBOX_N][ESP_LINE_SZ];
static uint8_t  esp_mbox_head  = 0;
static uint8_t  esp_mbox_count = 0;

static uint8_t esp_rx_pop(uint8_t *b)
{
    if (esp_rd == esp_wr)
        return 0;
    __disable_irq();
    *b = esp_ring[esp_rd];
    esp_rd = (uint16_t)((esp_rd + 1) & ESP_RING_MASK);
    __enable_irq();
    return 1;
}

static void esp_mbox_push(const char *s)
{
    if (esp_mbox_count < ESP_MBOX_N)
    {

        uint8_t t = (uint8_t)((esp_mbox_head + esp_mbox_count) % ESP_MBOX_N);
        strncpy(esp_mbox[t], s, ESP_LINE_SZ - 1);
        esp_mbox[t][ESP_LINE_SZ - 1] = '\0';
        esp_mbox_count++;
    }
}

static uint8_t esp_mbox_pop(char *out, uint16_t maxlen)
{
    if (esp_mbox_count == 0)
        return 0;
    strncpy(out, esp_mbox[esp_mbox_head], maxlen - 1);
    out[maxlen - 1] = '\0';
    esp_mbox_head = (uint8_t)((esp_mbox_head + 1) % ESP_MBOX_N);
    esp_mbox_count--;
    return 1;
}

static uint8_t esp_read_line(char *out, uint16_t maxlen, uint32_t timeout_ms)
{
    uint32_t deadline = HAL_GetTick() + timeout_ms;
    uint8_t  b;

    for (;;)
    {
        if (esp_rx_pop(&b))
        {
            if (b == '\n')
            {

                while (esp_acc_len > 0 && esp_acc[esp_acc_len - 1] == '\r')
                    esp_acc_len--;
                esp_acc[esp_acc_len] = '\0';

                uint16_t n = esp_acc_len;
                if (n >= maxlen) n = (uint16_t)(maxlen - 1);
                memcpy(out, esp_acc, n);
                out[n] = '\0';
                esp_acc_len = 0;
                return 0;
            }
            if (esp_acc_len < ESP_LINE_SZ - 1)
                esp_acc[esp_acc_len++] = (char)b;
            else
                esp_acc_len = 0;
        }
        else
        {
            if (timeout_ms == 0)
                return 1;
            if ((int32_t)(HAL_GetTick() - deadline) >= 0)
                return 1;
            HAL_Delay(1);
        }
    }
}

static uint8_t esp_is_event(const char *line)
{
    if (line[0] == '+')
        return 1;
    if (strstr(line, "WIFI CONNECTED"))  return 1;
    if (strstr(line, "WIFI GOT IP"))     return 1;
    if (strstr(line, "WIFI DISCONNECT")) return 1;
    return 0;
}

static uint8_t esp_wait_result(const char *ok1, const char *ok2,
                               const char *err, uint32_t timeout_ms)
{
    uint32_t deadline = HAL_GetTick() + timeout_ms;
    static char line[ESP_LINE_SZ];

    for (;;)
    {
        uint32_t now = HAL_GetTick();
        if ((int32_t)(now - deadline) >= 0)
            return 1;

        uint32_t wait = (uint32_t)(deadline - now);
        if (wait > 200) wait = 200;

        if (esp_read_line(line, sizeof(line), wait) == 0)
        {

            if (err && strstr(line, err))  return 2;
            if (ok1 && strstr(line, ok1))  return 0;
            if (ok2 && strstr(line, ok2))  return 0;
            if (esp_is_event(line))        esp_mbox_push(line);

        }
    }
}

static uint8_t esp_wait_char(char ch, uint32_t timeout_ms)
{
    uint32_t deadline = HAL_GetTick() + timeout_ms;
    uint8_t  b;

    while ((int32_t)(HAL_GetTick() - deadline) < 0)
    {
        if (esp_rx_pop(&b))
        {
            if (b == (uint8_t)ch) return 0;

        }
        else
            HAL_Delay(1);
    }
    return 1;
}

void ESP_Uart_Init(void)
{

    HAL_NVIC_SetPriority(USART1_IRQn, 6, 0);
    HAL_NVIC_EnableIRQ(USART1_IRQn);
    USART1->CR1 |= USART_CR1_RXNEIE;
}

void ESP_Uart_Irq(void)
{
    uint32_t sr = USART1->SR;
    if (sr & USART_SR_RXNE)
    {
        uint8_t d = (uint8_t)USART1->DR;
        uint16_t next = (uint16_t)((esp_wr + 1) & ESP_RING_MASK);
        if (next != esp_rd)
        {
            esp_ring[esp_wr] = d;
            esp_wr = next;
        }

    }
    else if (sr & USART_SR_ORE)
    {
        (void)USART1->DR;
    }
}

void ESP_FlushRx(void)
{

    __disable_irq();
    esp_rd = esp_wr = 0;
    __enable_irq();
    esp_acc_len  = 0;
    esp_mbox_head = 0;
    esp_mbox_count = 0;
}

void ESP_PollEvents(void)
{

    static char line[ESP_LINE_SZ];
    while (esp_read_line(line, sizeof(line), 0) == 0)
    {
        if (esp_is_event(line))
            esp_mbox_push(line);
    }
}

uint8_t ESP_EventGet(char *out, uint16_t maxlen)
{

    return esp_mbox_pop(out, maxlen);
}

static void ESP_SendBytes(const char *data, uint16_t len)
{

    uint16_t i;
    for (i = 0; i < len; i++)
    {
        uint32_t t0 = HAL_GetTick();
        while ((USART1->SR & USART_SR_TXE) == 0) { if ((HAL_GetTick() - t0) > 100U) return; }
        USART1->DR = (uint8_t)data[i];
    }
}

static void ESP_SendCmd(const char *line)
{

    ESP_SendBytes(line, (uint16_t)strlen(line));
    ESP_SendBytes("\r\n", 2);
}

uint8_t ESP_SendAt(const char *at, uint32_t ms)
{
    ESP_SendCmd(at);
    return esp_wait_result("OK", NULL, "ERROR", ms);
}

uint8_t ESP_JoinWiFi(const char *ssid, const char *pwd)
{
    uint8_t  ret, i;
    static char at[220];

    for (i = 0; i < 3; i++)
    {
        if (i > 0)
        {
            DBG_OUT("[ESP] wifi retry %d", i + 1);
            HAL_Delay(1500);
        }

        ESP_FlushRx();

        ret = ESP_SendAt("AT", 3000);
        if (ret != 0)
        {
            DBG_OUT("[ESP] no response AT (查供电/接线)");
            continue;
        }
        ESP_SendAt("ATE0", 1000);

        if (ESP_SendAt("AT+CWMODE=1", 3000) != 0)
            continue;

        snprintf(at, sizeof(at), "AT+CWJAP=\"%s\",\"%s\"", ssid, pwd);
        ESP_SendCmd(at);

        ret = esp_wait_result("WIFI GOT IP", "OK", "ERROR", 20000);
        if (ret == 0)
        {
            DBG_OUT("[ESP] wifi ok");
            return 0;
        }
        DBG_OUT("[ESP] join wifi fail ret=%d", ret);
    }
    return 1;
}

uint8_t ESP_MqttLogin(const char *client_id, const char *username,
                      const char *password, const char *host, uint16_t port)
{
    static char at[260];

    DBG_OUT("[ESP] clean old mqtt session...");
    ESP_SendCmd("AT+MQTTCLEAN=0");
    esp_wait_result("OK", "ERROR", "ERROR", 2000);
    HAL_Delay(300);
    ESP_FlushRx();

    snprintf(at, sizeof(at),
             "AT+MQTTUSERCFG=0,1,\"%s\",\"%s\",\"123456\",0,0,\"\"",
             client_id, username);
    if (ESP_SendAt(at, 3000) != 0)
    {
        DBG_OUT("[ESP] USERCFG fail");
        return 2;
    }

    snprintf(at, sizeof(at), "AT+MQTTCLIENTID=0,\"%s\"", client_id);
    if (ESP_SendAt(at, 3000) != 0) { DBG_OUT("[ESP] CLIENTID fail"); return 3; }

    snprintf(at, sizeof(at), "AT+MQTTUSERNAME=0,\"%s\"", username);
    if (ESP_SendAt(at, 3000) != 0) { DBG_OUT("[ESP] USERNAME fail"); return 4; }

    snprintf(at, sizeof(at), "AT+MQTTPASSWORD=0,\"%s\"", password);
    if (ESP_SendAt(at, 3000) != 0)
    {
        DBG_OUT("[ESP] PASSWORD fail len=%d (token太长?)", (int)strlen(password));
        return 5;
    }

    snprintf(at, sizeof(at), "AT+MQTTCONN=0,\"%s\",%u,1", host, (unsigned)port);
    if (ESP_SendAt(at, 10000) != 0)
    {
        DBG_OUT("[ESP] MQTTCONN fail (查 token/产品ID/设备名)");
        return 6;
    }
    DBG_OUT("[ESP] mqtt connected");
    return 0;
}

uint8_t ESP_MqttSubscribe(const char *topic, uint8_t qos)
{

    static char at[260];
    snprintf(at, sizeof(at), "AT+MQTTSUB=0,\"%s\",%u", topic, (unsigned)qos);
    return ESP_SendAt(at, 5000);
}

uint8_t ESP_MqttPublish(const char *topic, const char *payload, uint16_t len)
{
    static char at[260];

    snprintf(at, sizeof(at), "AT+MQTTPUBRAW=0,\"%s\",%u,0,0", topic, (unsigned)len);
    ESP_SendCmd(at);

    if (esp_wait_char('>', 3000) != 0)
    {
        DBG_OUT("[ESP] no > prompt");
        return 1;
    }

    ESP_SendBytes(payload, len);
    ESP_SendBytes("\r\n", 2);

    return esp_wait_result("OK", NULL, "ERROR", 3000);
}

void USART1_IRQHandler(void)
{
    ESP_Uart_Irq();
}
