#ifndef __IOT_CONFIG_H
#define __IOT_CONFIG_H

#include "main.h"

#define WIFI_SSID         "YOUR_WIFI_SSID"
#define WIFI_PASSWORD     "YOUR_WIFI_PASSWORD"

#define ONENET_PRODUCT_ID   "YOUR_PRODUCT_ID"
#define ONENET_DEVICE_NAME  "YOUR_DEVICE_NAME"

#define ONENET_DEVICE_TOKEN "YOUR_ONENET_DEVICE_TOKEN"

#define ONENET_MQTT_HOST    "mqtts.heclouds.com"
#define ONENET_MQTT_PORT    1883

#define ID_TEMPERATURE    "CurrentTemperature"
#define ID_HUMIDITY       "CurrentHumidity"
#define ID_LED            "LED1"

#define SENSOR_REPORT_PERIOD_MS   5000
#define DHT_READ_PERIOD_MS        2000
#define DEBUG_PRINT_ENABLE        1

#endif
