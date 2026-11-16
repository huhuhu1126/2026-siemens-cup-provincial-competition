#ifndef __PROTOCOL_H
#define __PROTOCOL_H

#include "HeaderFiles.h"

#define PROTOCOL_RX_MAX_LEN      128
#define PROTOCOL_BIN_MAX_LEN     64
#define CMD_ENTER_BOOTLOADER 0x03FF

void Protocol_SendFrame(uint16_t dev_id,uint8_t frame_type,uint16_t cmd,uint8_t *data,uint8_t len);
void Protocol_SendError(void);

void Protocol_1msTick(void);
void Protocol_SendHeartbeat(void);


void BootFlag_Set(void);
uint8_t BootFlag_IsSet(void);
void BootFlag_Clear(void);

void Protocol_Task(void);

#endif
