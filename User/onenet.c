#include "config.h"
#include "onenet.h"
#include "esp8266.h"
#include "debug.h"
#include <string.h>
#include <stdio.h>

static char t_post[160];
static char t_post_reply[160];
static char t_set[160];
static char t_set_reply[160];

static char json_buf[300];
static unsigned long post_seq = 0;

void ONENET_TopicInit(void)
{

    snprintf(t_post,       sizeof(t_post),       "$sys/%s/%s/thing/property/post",        ONENET_PRODUCT_ID, ONENET_DEVICE_NAME);
    snprintf(t_post_reply, sizeof(t_post_reply), "$sys/%s/%s/thing/property/post/reply",   ONENET_PRODUCT_ID, ONENET_DEVICE_NAME);
    snprintf(t_set,        sizeof(t_set),        "$sys/%s/%s/thing/property/set",         ONENET_PRODUCT_ID, ONENET_DEVICE_NAME);
    snprintf(t_set_reply,  sizeof(t_set_reply),  "$sys/%s/%s/thing/property/set_reply",    ONENET_PRODUCT_ID, ONENET_DEVICE_NAME);
}

const char *ONENET_TopicSet(void)        { return t_set; }
const char *ONENET_TopicSetReply(void)   { return t_set_reply; }
const char *ONENET_TopicPost(void)       { return t_post; }
const char *ONENET_TopicPostReply(void)  { return t_post_reply; }

uint8_t ONENET_PublishState(float temp, float humi, uint8_t ledOn)
{
    int n;

    if (++post_seq > 999999UL) post_seq = 1;

    n = snprintf(json_buf, sizeof(json_buf),
                 "{\"id\":\"%lu\",\"params\":{"
                 "\"%s\":{\"value\":%d},"
                 "\"%s\":{\"value\":%d},"
                 "\"%s\":{\"value\":%s}}}",
                 post_seq,
                 ID_TEMPERATURE, (int)temp,
                 ID_HUMIDITY,    (int)humi,
                 ID_LED,         ledOn ? "true" : "false");

    if (n <= 0 || (unsigned)n >= sizeof(json_buf))
        return 1;

    return ESP_MqttPublish(t_post, json_buf, (uint16_t)n);
}

uint8_t ONENET_ReplySetOk(const char *msgId)
{
    int n = snprintf(json_buf, sizeof(json_buf),
                     "{\"id\":\"%s\",\"code\":200,\"msg\":\"success\"}",
                     msgId);
    if (n <= 0 || (unsigned)n >= sizeof(json_buf))
        return 1;
    return ESP_MqttPublish(t_set_reply, json_buf, (uint16_t)n);
}

static int parse_value_token(const char *tok)
{
    if (strncmp(tok, "true", 4) == 0)  return 1;
    if (strncmp(tok, "false", 5) == 0) return 0;

    int val = 0, sign = 1;
    if (*tok == '-') { sign = -1; tok++; }
    while (*tok >= '0' && *tok <= '9')
    {
        val = val * 10 + (*tok - '0');
        tok++;
    }
    return val * sign;
}

uint8_t ONENET_ParseSetJson(const char *json, onenet_set_msg_t *out)
{
    const char *p, *q, *colon;
    const char *accepted[] = { ID_LED };

    char token[24];
    uint8_t i;
    uint16_t len;

    memset(out, 0, sizeof(onenet_set_msg_t));

    p = strstr(json, "\"id\":\"");
    if (!p) return 1;
    p += 6;
    q = strchr(p, '"');
    if (!q) return 1;
    len = (uint16_t)(q - p);
    if (len >= sizeof(out->id)) len = (uint16_t)(sizeof(out->id) - 1);
    memcpy(out->id, p, len);
    out->id[len] = '\0';

    for (i = 0; i < sizeof(accepted) / sizeof(accepted[0]); i++)
    {
        p = strstr(json, accepted[i]);
        if (!p) continue;
        p += strlen(accepted[i]);
        if (*p != '"') continue;
        colon = strchr(p, ':');
        if (!colon) continue;
        colon++;
        while (*colon == ' ' || *colon == '\t') colon++;
        q = colon;
        while (*q && *q != ',' && *q != '}' && *q != ' ' && *q != '\t') q++;

        len = (uint16_t)(q - colon);
        if (len >= sizeof(token)) len = (uint16_t)(sizeof(token) - 1);
        memcpy(token, colon, len);
        token[len] = '\0';

        strncpy(out->identifier, accepted[i], sizeof(out->identifier) - 1);
        out->value = parse_value_token(token);
        return 0;
    }
    return 0;

}
