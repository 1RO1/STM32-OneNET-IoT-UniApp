#ifndef __USER_DEBUG_H
#define __USER_DEBUG_H

#include "config.h"

#if (DEBUG_PRINT_ENABLE == 1)
  #define DBG_OUT(fmt, ...)  DBG_Printf(fmt "\r\n", ##__VA_ARGS__)
#else
  #define DBG_OUT(fmt, ...)  ((void)0)
#endif

void DBG_Uart_Init(void);
void DBG_Print(const char *str);
int  DBG_Printf(const char *fmt, ...);

#endif
