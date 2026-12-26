#ifndef __USER_ONENET_H
#define __USER_ONENET_H

#include <stdint.h>

typedef struct
{
    char id[32];
    char identifier[40];
    int  value;
} onenet_set_msg_t;

void ONENET_TopicInit(void);

const char *ONENET_TopicSet(void);
const char *ONENET_TopicSetReply(void);
const char *ONENET_TopicPost(void);
const char *ONENET_TopicPostReply(void);

uint8_t ONENET_PublishState(float temp, float humi, uint8_t ledOn);

uint8_t ONENET_ReplySetOk(const char *msgId);

uint8_t ONENET_ParseSetJson(const char *json, onenet_set_msg_t *out);

#endif
