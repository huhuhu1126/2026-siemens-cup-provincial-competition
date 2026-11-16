/************************************************************
 * 版权：2025CIMC Copyright。 
 * 文件：Function.h
 * 作者: Lingyu Meng
 * 平台: 2025CIMC IHD-V04
 * 版本: Lingyu Meng     2025/2/16     V0.01    original
************************************************************/

#ifndef __FUNCTION_H
#define __FUNCTION_H


#include "HeaderFiles.h"

#define BKP_RESET_FLAG_ADDR 0x50  // 备份寄存器地址

typedef enum
{
    APP_STATE_IDLE = 0,
    APP_STATE_AUTO_SAMPLE,
    APP_STATE_BOOTLOADER
} app_state_t;

void System_Init(void);
void UsrFunction(void);

void APP_SetState(app_state_t state);
app_state_t APP_GetState(void);
void APP_1msTick(void);
void APP_EnterDeepSleep(void);

void _soft_delay_(uint32_t time);
void rcu_config(void);
extern volatile uint8_t g_reset_flag;

#endif


/****************************End*****************************/

