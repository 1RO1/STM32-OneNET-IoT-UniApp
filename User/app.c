#include "main.h"
#include "config.h"
#include "app.h"
#include "esp8266.h"
#include "onenet.h"
#include "dht11.h"
#include "debug.h"
#include <string.h>
#include <stdlib.h>

#define CONN_RETRY_MS   10000UL

#define LED_PORT   GPIOA
#define LED_PIN    GPIO_PIN_0

static void LED_Write(uint8_t on)
{
    HAL_GPIO_WritePin(LED_PORT, LED_PIN, on ? GPIO_PIN_SET : GPIO_PIN_RESET);
}

static void LED_Init(void)
{
    GPIO_InitTypeDef g = {0};
    __HAL_RCC_GPIOA_CLK_ENABLE();
    g.Pin   = LED_PIN;
    g.Mode  = GPIO_MODE_OUTPUT_PP;
    g.Pull  = GPIO_NOPULL;
    g.Speed = GPIO_SPEED_FREQ_LOW;
    HAL_GPIO_Init(LED_PORT, &g);
    LED_Write(0);
}

static uint8_t  connected   = 0;
static uint8_t  boot_flushed= 0;
static uint8_t  sensor_ok   = 0;
static uint8_t  pub_fail    = 0;
static uint32_t s_last_retry= 0;
static uint32_t s_last_dht  = 0;
static uint32_t s_last_pub  = 0;
static float    s_temp = 0.0f;
static float    s_humi = 0.0f;
static uint8_t  s_led  = 0;

static uint8_t split_topic_payload(const char *ev, char *topic, uint16_t tmax,
                                   char *payload, uint16_t pmax)
{
    const char *p, *q, *s;
    uint16_t n;

    p = strstr(ev, "MQTTSUBRECV:");
    if (!p) return 0;

    q = strchr(p, '"');
    if (!q) return 0;
    q++;
    s = strchr(q, '"');
    if (!s) return 0;

    n = (uint16_t)(s - q);
    if (n >= tmax) n = (uint16_t)(tmax - 1);
    memcpy(topic, q, n);
    topic[n] = '\0';

    p = s + 1;
    p = strchr(p, ',');   if (!p) return 0;
    p = strchr(p + 1, ','); if (!p) return 0;
    p++;

    n = (uint16_t)strlen(p);
    if (n >= pmax) n = (uint16_t)(pmax - 1);
    memcpy(payload, p, n);
    payload[n] = '\0';
    return 1;
}

static void handle_event(const char *ev)
{

    if (strstr(ev, "+MQTTDISCONNECTED") || strstr(ev, "WIFI DISCONNECT"))
    {
        DBG_OUT("[ev] link lost, will reconnect later");
        connected = 0;
        return;
    }

    if (strstr(ev, "+MQTTCONNECTED"))
    {
        DBG_OUT("[ev] mqtt connected");
        return;
    }

    if (strstr(ev, "+MQTTSUBRECV"))
    {

        static char topic[170];
        static char payload[300];
        onenet_set_msg_t setmsg;

        if (!split_topic_payload(ev, topic, sizeof(topic), payload, sizeof(payload)))
            return;

        if (strcmp(topic, ONENET_TopicSet()) == 0)
        {

            if (ONENET_ParseSetJson(payload, &setmsg) == 0 && setmsg.id[0] != '\0')
            {

                ONENET_ReplySetOk(setmsg.id);
                DBG_OUT("[ev] set id=%s ident=%s val=%d",
                        setmsg.id, setmsg.identifier, setmsg.value);

                if (strcmp(setmsg.identifier, ID_LED) == 0)
                {
                    s_led = setmsg.value ? 1 : 0;
                    LED_Write(s_led);

                    ONENET_PublishState(s_temp, s_humi, s_led);
                }
            }
        }
        else if (strcmp(topic, ONENET_TopicPostReply()) == 0)
        {

            const char *pc = strstr(payload, "\"code\":");
            const char *pm = strstr(payload, "\"msg\":");
            const char *q;
            long code = -999;
            char msg[80];
            uint16_t n = 0;

            if (pc)  code = strtol(pc + 7, NULL, 10);
            msg[0] = '\0';
            if (pm)
            {
                q = pm + 6;
                while (*q == ' ' || *q == '\t') q++;
                while (*q && *q != '"' && *q != ',' && n < sizeof(msg) - 1)
                    msg[n++] = *q++;
                msg[n] = '\0';
            }
            DBG_OUT("[ev] POST-ACK code=%ld msg=%s", code, msg);
        }
    }
}

static void try_connect(void)
{
    uint8_t ret;

    DBG_OUT("== try connect... ==");

    if (ESP_JoinWiFi(WIFI_SSID, WIFI_PASSWORD) != 0)
    {
        DBG_OUT("[ESP] wifi join fail");
        return;
    }

    ret = ESP_MqttLogin(ONENET_DEVICE_NAME,
                        ONENET_PRODUCT_ID,
                        ONENET_DEVICE_TOKEN,
                        ONENET_MQTT_HOST, ONENET_MQTT_PORT);
    if (ret != 0)
    {
        DBG_OUT("[ESP] mqtt connect fail ret=%d (查token/产品ID/设备名)", ret);
        return;
    }

    ESP_MqttSubscribe(ONENET_TopicSet(), 0);
    ESP_MqttSubscribe(ONENET_TopicPostReply(), 0);

    connected = 1;
    pub_fail  = 0;

    s_last_pub = HAL_GetTick() - SENSOR_REPORT_PERIOD_MS + 1000UL;
    LED_Write(s_led);
    DBG_OUT("== connect & subscribe ok ==");
}

static void read_sensor_and_report(void)
{
    uint32_t now = HAL_GetTick();
    uint8_t  ret;

    if ((now - s_last_dht) >= DHT_READ_PERIOD_MS)
    {
        s_last_dht = now;
        float t = 0.0f, h = 0.0f;
        if (DHT11_Read(&t, &h) == 0)
        {
            s_temp = t; s_humi = h;
            sensor_ok = 1;
            DBG_OUT("[dht] t=%d C h=%d%%", (int)s_temp, (int)s_humi);
        }
        else if (sensor_ok)
        {
            DBG_OUT("[dht] read fail");
        }
    }

    if (connected && (now - s_last_pub) >= SENSOR_REPORT_PERIOD_MS)
    {
        s_last_pub = now;
        DBG_OUT("[app] >>publish t=%d h=%d led=%d",
                (int)s_temp, (int)s_humi, (int)s_led);

        ret = ONENET_PublishState(s_temp, s_humi, s_led);
        if (ret != 0)
        {

            if (++pub_fail >= 2)
            {
                DBG_OUT("[app] publish fail, mark offline");
                pub_fail = 0;
                connected = 0;
            }
        }
        else
            pub_fail = 0;
    }
}

void App_Init(void)
{
    HAL_NVIC_SetPriorityGrouping(NVIC_PRIORITYGROUP_4);

    DBG_Uart_Init();
    DBG_OUT("=========== IoT demo boot ===========");

    ONENET_TopicInit();
    LED_Init();

    ESP_Uart_Init();
    DBG_OUT("init done, wait esp...");
}

void App_Loop(void)
{
    uint32_t now = HAL_GetTick();

    if (!boot_flushed)
    {
        if (now >= 600)
        {
            ESP_FlushRx();
            boot_flushed = 1;
        }
        return;
    }

    ESP_PollEvents();
    {
        static char ev[420];
        while (ESP_EventGet(ev, sizeof(ev)))
            handle_event(ev);
    }

    if (!connected && (s_last_retry == 0 || (now - s_last_retry) >= CONN_RETRY_MS))
    {
        s_last_retry = now;
        try_connect();
    }

    read_sensor_and_report();
}
