#include "PT100.h"

/************************* 宏定义 *************************/
#define AD3344_CONFIG_DEFAULT     0x058B   /* 上电默认值 */
#define AD3344_CONFIG_PGA_6144    0x0000		/* PGA[2:0]=010：±6.144V */

#define AD3344_CONFIG_PGA_4096    0x0200		/* PGA[2:0]=010：±4.096V */
#define AD3344_CONFIG_PGA_2048    0x0400   /* PGA[2:0]=010：±2.048V */
#define AD3344_CONFIG_MUX_AIN01   0x0000   /* MUX[2:0]=000：AINP=AIN0, AINN=AIN1（差分） */
#define AD3344_CONFIG_MUX_AIN0_GND 0x2000  /* MUX[2:0]=100：单端 AIN0 对 GND */
#define AD3344_CONFIG_MUX_AIN1_GND 0x2400   // MUX[2:0]=101：AINP=AIN1, AINN=GND
#define AD3344_CONFIG_MODE_CONT   0x0000   /* MODE=0：连续转换模式 */
#define AD3344_CONFIG_MODE_SINGLE 0x0100   /* MODE=1：掉电及单次模式 */
#define AD3344_CONFIG_DR_20SPS   0x0000    /* DR[2:0]=000：20 SPS */
#define AD3344_CONFIG_DR_100SPS  0x0020    /* DR[2:0]=100：100 SPS */
#define AD3344_CONFIG_DR_1KSPS   0x00E0    /* DR[2:0]=111：1000 SPS */
#define AD3344_CONFIG_NOP_ENABLE 0x000A    /* NOP[1:0]=01：允许写入配寄存器 */
#define AD3344_CONFIG_OS_START   0x8000    /* OS=1：启动单次转换 */

/* 引脚定义 */
#define AD3344_CS_PORT    GPIOA
#define AD3344_CS_PIN     GPIO_PIN_4
#define AD3344_DRDY_PORT  GPIOB
#define AD3344_DRDY_PIN   GPIO_PIN_0
volatile uint8_t ad3344_data_ready = 0;   /* 数据就绪标志（在中断中置1） */
volatile int32_t ad3344_result = 0;        /* 存放16位转换结果（二进制补码） */
/************************ 变量定义 ************************/


/************************ 函数定义 ************************/

/**
 * @brief  初始化SPI0及控制引脚
 * @note   仅需调用一次。SPI配置为全双工主机模式、模式1（CPOL=0 CPHA=1）、
 *         8位数据帧（因软件拆分16位操作）、MSB先，分频系数32，
 *         适用GD30AD3344（参考手册5.6节时序）【GD30AD3344手册?P5-L40-L50】。
 */
void ad3344_spi_init(void)
{
    /* 使能时钟 */
    rcu_periph_clock_enable(RCU_GPIOA);
    rcu_periph_clock_enable(RCU_GPIOB);
    rcu_periph_clock_enable(RCU_SPI0);

    /* ---- GPIO：SCK(PA5)、MISO(PA6)、MOSI(PA7) 复用 ---- */
    gpio_af_set(GPIOA, GPIO_AF_5, GPIO_PIN_5 | GPIO_PIN_6 | GPIO_PIN_7);
    gpio_mode_set(GPIOA, GPIO_MODE_AF, GPIO_PUPD_NONE,
                  GPIO_PIN_5 | GPIO_PIN_6 | GPIO_PIN_7);
    gpio_output_options_set(GPIOA, GPIO_OTYPE_PP, GPIO_OSPEED_50MHZ,
                            GPIO_PIN_5 | GPIO_PIN_7);

    /* ---- CS(PA4) 推挽输出，初始高 ---- */
    gpio_mode_set(GPIOA, GPIO_MODE_OUTPUT, GPIO_PUPD_NONE, GPIO_PIN_4);
    gpio_output_options_set(GPIOA, GPIO_OTYPE_PP, GPIO_OSPEED_50MHZ, GPIO_PIN_4);
    GPIO_BOP(GPIOA) = GPIO_PIN_4;  /* 拉高片选 */

    /* ---- DRDY(PB0) 输入，上升/下降沿中断 ---- */
    gpio_mode_set(GPIOB, GPIO_MODE_INPUT, GPIO_PUPD_NONE, GPIO_PIN_0);

    /* ---- SPI参数初始化 ---- */
    spi_parameter_struct spi_init_struct;
    spi_struct_para_init(&spi_init_struct);
    spi_init_struct.trans_mode        = SPI_TRANSMODE_FULLDUPLEX;
    spi_init_struct.device_mode       = SPI_MASTER;
    spi_init_struct.frame_size        = SPI_FRAMESIZE_8BIT;
    spi_init_struct.clock_polarity_phase = SPI_CK_PL_LOW_PH_1EDGE;  /* CPOL=0, CPHA=1 */
    spi_init_struct.nss               = SPI_NSS_SOFT;
    spi_init_struct.prescale          = SPI_PSC_32;
    spi_init_struct.endian            = SPI_ENDIAN_MSB;
    spi_init(SPI0, &spi_init_struct);
    spi_enable(SPI0);
}

/**
 * @brief  配置PB0外部中断，用于检测DRDY下降沿
 */
void ad3344_drdy_interrupt_init(void)
{
    /* 使能SYSCFG时钟 */
    rcu_periph_clock_enable(RCU_SYSCFG);

    /* 连接PB0到EXTI0 */
    syscfg_exti_line_config(EXTI_SOURCE_GPIOB, EXTI_SOURCE_PIN0);

    /* 配置EXTI */
    exti_init(EXTI_0, EXTI_INTERRUPT, EXTI_TRIG_FALLING);
    exti_interrupt_flag_clear(EXTI_0);

    /* NVIC配置 */
    nvic_priority_group_set(NVIC_PRIGROUP_PRE2_SUB2);
    nvic_irq_enable(EXTI0_IRQn, 2, 0);
}
/**
 * @brief  向AD3344以16位帧发送数据（即写16位配置寄存器）
 * @note   手册P15：写配置时必须在SCLK下降沿将数据锁存入DIN，且NOP[1:0]必须为01
 */
void ad3344_spi_write_16bit(uint16_t data)
{
    GPIO_BC(GPIOA) = GPIO_PIN_4;          /* CS 拉低 */

    /* 发送高8位 */
    while (RESET == spi_i2s_flag_get(SPI0, SPI_FLAG_TBE));
    spi_i2s_data_transmit(SPI0, (uint8_t)(data >> 8));
    while (RESET == spi_i2s_flag_get(SPI0, SPI_FLAG_RBNE));
    spi_i2s_data_receive(SPI0);           /* 清空接收缓冲，忽略读到的无效数据 */

    /* 发送低8位 */
    while (RESET == spi_i2s_flag_get(SPI0, SPI_FLAG_TBE));
    spi_i2s_data_transmit(SPI0, (uint8_t)(data & 0xFF));
    while (RESET == spi_i2s_flag_get(SPI0, SPI_FLAG_RBNE));
    spi_i2s_data_receive(SPI0);

    GPIO_BOP(GPIOA) = GPIO_PIN_4;         /* CS 拉高，结束写入 */
}


/**
 * @brief  配置AD3344并启动单次转换
 * @param  mux_sel    输入通道选择 @ref AD3344_CONFIG_MUX_xxx
 * @param  pga_gain   PGA增益/量程选择 @ref AD3344_CONFIG_PGA_xxx
 * @note   写入配寄存器后，再额外写一次OS位启动转换
 */
void ad3344_start_single_conversion(uint16_t mux_sel, uint16_t pga_gain)
{
    uint16_t config_word;

    /* 构建配字：单次模式 + 指定通道/增益 + 100SPS + NOP写使能位 */
    config_word = AD3344_CONFIG_MODE_SINGLE 
                | mux_sel
                | pga_gain
                | AD3344_CONFIG_DR_100SPS
                | AD3344_CONFIG_NOP_ENABLE;
    ad3344_spi_write_16bit(config_word);

    /* 再次写入OS=1启动转换 */
    config_word |= AD3344_CONFIG_OS_START;
    ad3344_spi_write_16bit(config_word);
}

/**
 * @brief  从AD3344读取16位转换结果（CS用PA4控制）
 * @return 16位有符号转换结果（二进制补码）
 * @note   手册P12-14：CS拉低后半双工读取16位；手册P2：SCLK低电平≤28ms防接口复位
 */
int32_t ad3344_read_conversion(void)
{
    uint8_t  high_byte, low_byte;
    uint16_t raw;
    int32_t  result;

    GPIO_BC(GPIOA) = GPIO_PIN_4;              /* CS 拉低，启动读取 */

    /* ---- 读高8位 ---- */
    while (RESET == spi_i2s_flag_get(SPI0, SPI_FLAG_TBE));
    spi_i2s_data_transmit(SPI0, 0x00);        /* 发送哑字节，产生SCLK时钟 */
    while (RESET == spi_i2s_flag_get(SPI0, SPI_FLAG_RBNE));
    high_byte = spi_i2s_data_receive(SPI0);

    /* ---- 读低8位 ---- */
    while (RESET == spi_i2s_flag_get(SPI0, SPI_FLAG_TBE));
    spi_i2s_data_transmit(SPI0, 0x00);
    while (RESET == spi_i2s_flag_get(SPI0, SPI_FLAG_RBNE));
    low_byte = spi_i2s_data_receive(SPI0);

    GPIO_BOP(GPIOA) = GPIO_PIN_4;             /* CS 拉高，结束通信 */

    raw    = ((uint16_t)high_byte << 8) | low_byte;  /* 合并为16位原始值 */
    result = (int32_t)raw - 32768;                           /* 转为有符号二进制补码 */

//		result = (int32_t)raw;
		//printf("%d\r\n",result);
    return result;
}



/**************************************************************************
*   函数名称 :Res_Value[]
*   函数功能 :PT100电阻--温度分度表
***************************************************************************/
float Res_Value[]={
80.30,80.70,8.10,81.15,81.89,82.29,82.69,83.08,83.48,83.87,							//-50, ~  --40
84.27,84.67,85.06,85.46,85.85,86.25,86.64,87.04,87.43,87.83,           //-40℃  ~ -31℃	
88.22,88.62,89.01,89.40,89.80,90.19,90.59,90.98,91.37,91.77,           //-30℃  ~ -21℃
92.16,92.55,92.95,93.34,93.73,94.12,94.52,94.91,95.30,95.69,           //-20℃  ~ -11℃
96.09,96.48,96.87,97.26,97.65,98.04,98.44,98.83,99.22,99.61,           //-10℃  ~  -1℃
100.00,100.39,100.78,101.17,101.56,101.95,102.34,102.73,103.12,103.51, //  0℃  ~   9℃
103.90,104.29,104.68,105.07,105.46,105.85,106.24,106.63,107.02,107.40, // 10℃  ~  19℃
107.79,108.18,108.57,108.96,109.35,109.73,110.12,110.51,110.90,111.29, // 20℃  ~  29℃
111.67,112.06,112.45,112.83,113.22,113.61,114.00,114.38,114.77,115.15, // 30℃  ~  39℃
115.54,115.93,116.31,116.70,117.08,117.47,117.86,118.24,118.63,119.01, // 40℃  ~  49℃
119.40,119.78,120.17,120,55,120.94,121.32,121.71,122.09,122.47,122.86, // 50℃  ~  59℃
123.24,123.63,124.01,124.39,124.78,125.16,125.54,125.93,126.31,126.69, // 60℃  ~  69℃
127.08,127.46,127.84,128.22,128.61,128.99,129.37,129.75,130.13,130.52, // 70℃  ~  79℃
130.90,131.28,131.66,132.04,132.42,132.80,133.18,133.57,133.95,134.33, // 80℃  ~  89℃
134.71,135.09,135.47,135.85,136.23,136.61,136.99,137.37,137.75,138.13, // 90℃  ~  99℃
138.51,138.88,139.26,139.64,140.02,140.40,140.78,141.16,141.54,141.91, //100℃  ~ 109℃
142.29,142.67,143.05,143.43,143.80,144.18,144.56,144.94,145.31,145.31, //110℃  ~ 119℃
146.07,146.44,146.82,147.20,147.57,147.95,148.33,148.70,149.08,149.46, //120℃  ~ 129℃
149.83,150.21,150.58,150.96,151.33,151.71,152.08,152.46,152.83,153,21,	//130  ~  139
153.58,153.96,154.33,154.71,155.08,155.46,155.83,156.20,156.58,156.95,		//140  ~  149
157.33,1570,158.07,158.45,158.82,159.19,159.56,159.9,160.31,160.68
};

/**************************************************************************
*   函数名称 :CalculateTemperature()
*   函数功能 :根据二分查表法将电阻值转换成对应的温度值
*   函数参数 :[fR] : 电阻值
*   函数返回 :温度值
***************************************************************************/
float CalculateTemperature(float fR)
{
	float fTemp;
	float fLowRValue;
	float fHighRValue;
	int   iTem;
	uint8_t i;
	uint8_t cBottom = 0;
	uint8_t cTop    = 209;
	if(fR > Res_Value[209])
		return 159;
	if(fR < Res_Value[0])
		return -50;
	for(i = 90;(cTop - cBottom) != 1; )     //二分查表法
	{
		if(fR < Res_Value[i])
		{
			cTop = i;
			i    = (cTop + cBottom) / 2;
		}
		else if(fR > Res_Value[i])
		{
			cBottom = i;
			i       = (cTop + cBottom) / 2;
		}
		else
		{
			iTem  = (uint8_t)i*1 - 50;
			fTemp = (float)iTem;
			return fTemp;
		}
		
	}
	iTem = (uint8_t)i * 1 - 50;
	fLowRValue  = Res_Value[cBottom];
	fHighRValue = Res_Value[cTop];
	fTemp       = ((fR - fLowRValue) * 1 / (fHighRValue - fLowRValue)) + iTem;
	return fTemp;
}

/**
 * @brief  PB0外部中断服务函数：响应AD3344的DRDY下降沿
 */
void EXTI0_IRQHandler(void)
{
    if (RESET != exti_interrupt_flag_get(EXTI_0)) {
        exti_interrupt_flag_clear(EXTI_0);
        ad3344_data_ready = 1;   /* 通知主循环：有新的转换数据待读取 */
    }
}

float PT100;

void PT100_init(void)
{
	ad3344_spi_init();                  /* SPI与GPIO初始化 */
  ad3344_drdy_interrupt_init();      /* DRDY中断初始化 */
	
	delay_1ms(1);
	
	ad3344_start_single_conversion(AD3344_CONFIG_MUX_AIN01,
                                   AD3344_CONFIG_PGA_4096);
}

void get_temper(void)
{
	float voltage = 0;
	
	float temper = 0;

      
  ad3344_result = ad3344_read_conversion();


	voltage = (float)ad3344_result * (4.096f / 32768.0f);

	voltage *= 2.0f;
				

	temper = CalculateTemperature( voltage / 0.016f ) - 15.203f;
	
	PT100 = temper;
	
	ad3344_start_single_conversion(AD3344_CONFIG_MUX_AIN01,
																 AD3344_CONFIG_PGA_4096);
	
}

