/************************************************************
 * 版权：2025CIMC Copyright。
 * 文件：usart.c
 * 作者: Jialei Zhao
 * 平台: 2025CIMC IHD-V04
 * 版本: Jialei Zhao     2025/12/30     V0.01    original
************************************************************/


/************************* 头文件 *************************/
#include "RS485.h"

/************************* 宏定义 *************************/



/************************ 变量定义 ************************/
static uint8_t Buf_Send[128];
__IO static uint8_t usart_send_len = 0;
__IO static uint8_t usart_send_index = 0;
__IO uint8_t usart_recvSuccess_flag = 1;

//uint8_t recv_buf[128] = { 0 };
uint8_t recv_buf[128];
uint8_t recv_len = 0;
uint8_t recv_real_buf_485[128];
uint8_t recv_real_len_485 = 0;
uint8_t recv_flag_485 = 0;
uint8_t usart_led_state = 0;

uint8_t uart_buffer[128];
__IO static uint8_t send_busy = 0;   

/************************ 函数定义 ************************/
void usart_485_CS(uint8_t cs);
//波特率转换
static uint32_t RS485_GetBaudrateValue(void)
{
    uint8_t baud = Param_GetBaudrate();

    if(baud == 0x11) return 4800U;
    if(baud == 0x12) return 9600U;
    if(baud == 0x13) return 19200U;
    if(baud == 0x14) return 115200U;

    return 19200U;
}

void usart_init_485(void)
{
    nvic_irq_enable(USART1_IRQn, 5, 0);
    rcu_periph_clock_enable(USARTX_RCU);
    rcu_periph_clock_enable(USART_PIN_RCU);
    rcu_periph_clock_enable(USART_485_CS_RCU);

    gpio_mode_set(USART_485_CS_PORT, GPIO_MODE_OUTPUT, GPIO_PUPD_PULLDOWN, USARTX_485_CS_Pin);
    gpio_output_options_set(USART_485_CS_PORT, GPIO_OTYPE_PP, GPIO_OSPEED_50MHZ, USARTX_485_CS_Pin);

    gpio_af_set(USART_PORT, GPIO_AF_7, USART_TX_Pin);
    gpio_mode_set(USART_PORT, GPIO_MODE_AF, GPIO_PUPD_NONE, USART_TX_Pin);
    gpio_output_options_set(USART_PORT, GPIO_OTYPE_PP, GPIO_OSPEED_50MHZ, USART_TX_Pin);

    gpio_af_set(USART_PORT, GPIO_AF_7, USART_RX_Pin);
    gpio_mode_set(USART_PORT, GPIO_MODE_AF, GPIO_PUPD_NONE, USART_RX_Pin);
    gpio_output_options_set(USART_PORT, GPIO_OTYPE_PP, GPIO_OSPEED_50MHZ, USART_RX_Pin);

    usart_deinit(USART);
    usart_baudrate_set(USART, RS485_GetBaudrateValue());
    usart_transmit_config(USART, USART_TRANSMIT_ENABLE);
    usart_receive_config(USART, USART_RECEIVE_ENABLE);

    usart_interrupt_enable(USART, USART_INT_RBNE);
    usart_interrupt_enable(USART, USART_INT_IDLE);
    usart_enable(USART);
}

void printf_485(uint8_t* str)
{
		uint8_t len;
		len = strlen((char *)str);
	
    if (len > sizeof(Buf_Send))
    {
        return;
    }

    while (send_busy);
    send_busy = 1;

    usart_485_CS(USARTX_485_Send);

    usart_interrupt_disable(USART, USART_INT_RBNE);
    usart_interrupt_disable(USART, USART_INT_IDLE);
    memcpy(Buf_Send, str, len);
    usart_send_len = len;
    usart_interrupt_enable(USART, USART_INT_TBE);

}

void usart_recv_buf_485(void)
{
    if (recv_flag_485)
    {
				sprintf((char *)uart_buffer,"485_RECV_OK\r\n");

        printf_485(uart_buffer);
				
        printf_485(recv_real_buf_485);
			
			
        recv_flag_485 = 0;
    }
}

void usart_485_CS(uint8_t cs)
{
    if (cs == 1)
    {
        gpio_bit_set(USART_485_CS_PORT, USARTX_485_CS_Pin);
    }
    else
    {
        gpio_bit_reset(USART_485_CS_PORT, USARTX_485_CS_Pin);
    }
    // delay_1ms(1);
}

void USART1_IRQHandler(void)
{
    if (usart_interrupt_flag_get(USART, USART_INT_FLAG_TBE))
    {
        if (usart_send_index < usart_send_len)
        {
            usart_data_transmit(USART, Buf_Send[usart_send_index]);
            usart_send_index++;
        }
        else
        {
            Buf_Send[usart_send_index] = '\0';
            usart_send_index = 0;
            usart_send_len = 0;
            usart_interrupt_disable(USART, USART_INT_TBE);
            usart_interrupt_enable(USART, USART_INT_TC);
        }
    }

    if (usart_interrupt_flag_get(USART, USART_INT_FLAG_TC))
    {
        usart_interrupt_flag_clear(USART, USART_INT_FLAG_TC);
        usart_interrupt_disable(USART, USART_INT_TC);
        usart_485_CS(USARTX_485_Receive);
        usart_interrupt_enable(USART, USART_INT_RBNE);
        usart_interrupt_enable(USART, USART_INT_IDLE);
        send_busy = 0;   
    }

    if (usart_interrupt_flag_get(USART, USART_INT_FLAG_RBNE) != RESET)
    {
        usart_recvSuccess_flag = 0;
        if (recv_len < sizeof(recv_buf))
        {
            recv_buf[recv_len++] = usart_data_receive(USART);
        }
    }

    if (usart_interrupt_flag_get(USART, USART_INT_FLAG_IDLE) != RESET && recv_len != 0)
    {
        memcpy(recv_real_buf_485, recv_buf, recv_len);
        recv_real_len_485 = recv_len;
        recv_real_buf_485[recv_real_len_485] = '\0';
        recv_len = 0;
        recv_flag_485 = 1;
        usart_data_receive(USART);
        usart_recvSuccess_flag = 1;
    }
}


