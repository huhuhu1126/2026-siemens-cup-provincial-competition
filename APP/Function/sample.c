#include "sample.h"


extern uint16_t adc_value;


static uint16_t g_dac_value = 0;

void Sample_Init(void)
{
    g_dac_value = 2048;
    dac_proc(g_dac_value);
}
float Sample_GetCH0(void)
{
    return (float)adc_value * Param_GetCH0Ratio();
}

float Sample_GetCH1(void)
{
    return (float)Sample_GetDacValue() * Param_GetCH1Ratio();
}

//extern volatile uint16_t ad3344_cfg_back;

float Sample_GetCH2(void)
{

		

    return (float)PT100;
}

void Sample_SetCH0Ratio(float ratio)
{
    Param_SetCH0Ratio(ratio);
}

void Sample_SetCH1Ratio(float ratio)
{
    Param_SetCH1Ratio(ratio);
}

float Sample_GetCH0Ratio(void)
{
    return Param_GetCH0Ratio();
}

float Sample_GetCH1Ratio(void)
{
    return Param_GetCH1Ratio();
}


void Sample_SetDacValue(uint16_t value)
{
    if (value > 4095)
    {
        value = 4095;
    }

    g_dac_value = value;
    dac_proc(g_dac_value);
}

uint16_t Sample_GetDacValue(void)
{
    return g_dac_value;
}
