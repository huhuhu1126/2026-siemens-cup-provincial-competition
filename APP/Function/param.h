#ifndef __PARAM_H
#define __PARAM_H

#include "HeaderFiles.h"

#define PARAM_MAGIC  0x55AA55AA
#define PARAM_ADDR   0x000000

typedef struct
{
    uint16_t device_id;
    uint8_t baudrate;

    float ch0_ratio;
    float ch1_ratio;

    float ch0_threshold;
    float ch1_threshold;

    uint8_t alarm_enable;

    uint32_t magic;
} param_t;

void Param_Init(void);
void Param_SetDefault(void);
void Param_Save(void);
void Param_Load(void);

uint16_t Param_GetDeviceID(void);
void Param_SetDeviceID(uint16_t id);

uint8_t Param_GetBaudrate(void);
void Param_SetBaudrate(uint8_t baudrate);

float Param_GetCH0Ratio(void);
float Param_GetCH1Ratio(void);
void Param_SetCH0Ratio(float ratio);
void Param_SetCH1Ratio(float ratio);

float Param_GetCH0Threshold(void);
float Param_GetCH1Threshold(void);
void Param_SetCH0Threshold(float threshold);
void Param_SetCH1Threshold(float threshold);

uint8_t Param_GetAlarmEnable(void);
void Param_SetAlarmEnable(uint8_t enable);

#endif
