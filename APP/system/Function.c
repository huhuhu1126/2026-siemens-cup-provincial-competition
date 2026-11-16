/************************************************************
 * 版权：2025CIMC Copyright。 
 * 文件：Function.c
 * 作者: Lingyu Meng
 * 平台: 2025CIMC IHD-V04
 * 版本: Lingyu Meng     2025/2/16     V0.01    original
************************************************************/


/************************* 头文件 *************************/

#include "Function.h"

/************************* 宏定义 *************************/
#define TEAM_ID_STR     "2026812995"
#define RCU_MODIFY_4(__delay)   do{                                     \
                                    volatile uint32_t i, reg;           \
                                    if(0 != __delay){                   \
                                        /* Insert a software delay */   \
                                        for(i=0; i<__delay; i++){       \
                                        }                               \
                                        reg = RCU_CFG0;                 \
                                        reg &= ~(RCU_CFG0_AHBPSC);      \
                                        reg |= RCU_AHB_CKSYS_DIV2;      \
                                        /* AHB = SYSCLK/2 */            \
                                        RCU_CFG0 = reg;                 \
                                        /* Insert a software delay */   \
                                        for(i=0; i<__delay; i++){       \
                                        }                               \
                                        reg = RCU_CFG0;                 \
                                        reg &= ~(RCU_CFG0_AHBPSC);      \
                                        reg |= RCU_AHB_CKSYS_DIV4;      \
                                        /* AHB = SYSCLK/4 */            \
                                        RCU_CFG0 = reg;                 \
                                        /* Insert a software delay */   \
                                        for(i=0; i<__delay; i++){       \
                                        }                               \
                                        reg = RCU_CFG0;                 \
                                        reg &= ~(RCU_CFG0_AHBPSC);      \
                                        reg |= RCU_AHB_CKSYS_DIV8;      \
                                        /* AHB = SYSCLK/8 */            \
                                        RCU_CFG0 = reg;                 \
                                        /* Insert a software delay */   \
                                        for(i=0; i<__delay; i++){       \
                                        }                               \
                                        reg = RCU_CFG0;                 \
                                        reg &= ~(RCU_CFG0_AHBPSC);      \
                                        reg |= RCU_AHB_CKSYS_DIV16;     \
                                        /* AHB = SYSCLK/16 */           \
                                        RCU_CFG0 = reg;                 \
                                        /* Insert a software delay */   \
                                        for(i=0; i<__delay; i++){       \
                                        }                               \
                                    }                                   \
                                }while(0)

/************************ 变量定义 ************************/

static app_state_t g_app_state = APP_STATE_IDLE;

static volatile uint32_t g_oled_tick = 0;
static volatile uint32_t g_led_tick  = 0;
static volatile uint32_t g_alarm_tick = 0;
volatile uint8_t g_reset_flag = 0;
																
static volatile uint32_t g_pt100_tick = 0;
																/************************ 函数定义 ************************/

void APP_SetState(app_state_t state)
{
    g_app_state = state;
}

app_state_t APP_GetState(void)
{
    return g_app_state;
}

void APP_1msTick(void)
{
    g_oled_tick++;
    g_led_tick++;
		g_alarm_tick++;
		Report_1msTick();
		Protocol_1msTick();
		g_pt100_tick++;
}

static void APP_OLEDTask(void)
{
    const char *state_str = "IDLE       ";

    if (g_app_state == APP_STATE_AUTO_SAMPLE)
    {
        state_str = "AutoSample";
    }
    else if (g_app_state == APP_STATE_BOOTLOADER)
    {
        state_str = "Bootloader";
    }

    //OLED_Clear();
    olde_printf(0, 0, TEAM_ID_STR);
    olde_printf(0, 16, state_str);
    OLED_Refresh();
}

static void APP_LEDTask(void)
{
    static uint8_t led_state = 0;
    app_state_t state = APP_GetState();

    if (state == APP_STATE_AUTO_SAMPLE)
    {
        LED1_ON(); // 常亮
    }
    else if (state == APP_STATE_IDLE)
    {
        led_state = !led_state;
        if (led_state)
            LED1_ON();
        else
            LED1_OFF();
    }
    else if (state == APP_STATE_BOOTLOADER)
    {
        LED1_OFF(); 
    }
}
void APP_EnterDeepSleep(void)
{
    
}
/************************************************************ 
 * Function :       System_Init
 * Comment  :       用于初始化MCU
 * Parameter:       null
 * Return   :       null
 * Author   :       Lingyu Meng
 * Date     :       2025-02-30 V0.1 original
************************************************************/
void System_Init(void)
{
		SCB->VTOR = 0x08011000;
		systick_config();
	
    usart_init();
    spi_flash_init();
	
		
	
		Param_Init();
    usart_init_485();
	
    ADC_port_init();
    //my_dac_init();
	
		PT100_init();

    RTC_Init();
    OLED_Init();
	
	
    usart_recv_buf_485();

		Sample_Init();
		Alarm_Init();
		Report_Init();


		LED_Init();
    KEY_Init();


    APP_SetState(APP_STATE_IDLE);	
    APP_OLEDTask();
		
		delay_1ms(200);
		Protocol_SendHeartbeat();
}


void UsrFunction(void)
{
		//PT100_init();
		
    while (1)
    {
				
				adc_proc();
				Protocol_Task();
				Report_Task();
			if (g_oled_tick >= 200)
        {
            g_oled_tick = 0;
            APP_OLEDTask();
						PT100_init();
						get_temper();
        }

        if (g_led_tick >= 1000)
        {
            g_led_tick = 0;
            APP_LEDTask();
        }
				if (g_alarm_tick >= 500)
				{
						g_alarm_tick = 0;
						Alarm_Task();
				}

    }
}
void _soft_delay_(uint32_t time)
{
    __IO uint32_t i;

    for (i = 0; i < time * 10; i++)
    {
    }
}

/****************************End*****************************/

