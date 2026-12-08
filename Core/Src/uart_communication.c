#include "uart_communication.h"

#include "command_parser.h"
#include "main.h"

#include <stdio.h>
#include <string.h>

#define UART_RX_QUEUE_SIZE      64U
#define ADC_PACKET_BUFFER_SIZE  24U
#define ACK_TIMEOUT_MS          3000U

extern ADC_HandleTypeDef hadc1;
extern UART_HandleTypeDef huart2;

typedef enum
{
  COMM_IDLE = 0U,
  COMM_WAIT_ACK
} CommunicationState;

static uint8_t uart_rx_byte;
static volatile uint8_t uart_rx_queue[UART_RX_QUEUE_SIZE];
static volatile uint8_t uart_rx_head;
static volatile uint8_t uart_rx_tail;
static volatile uint8_t uart_rx_overflow;

static CommunicationState communication_state = COMM_IDLE;
static uint16_t last_adc_value;
static char last_adc_packet[ADC_PACKET_BUFFER_SIZE];
static uint32_t last_packet_tick;

static uint8_t UART_RxQueue_Pop(uint8_t *byte);
static uint16_t ADC_ReadValue(void);
static void UART_SendLastPacket(void);
static void CommunicationFsm_HandleCommand(CommandType command);

void UARTCommunication_Init(void)
{
  if (HAL_UART_Receive_IT(&huart2, &uart_rx_byte, 1U) != HAL_OK)
  {
    Error_Handler();
  }
}

void UARTCommunication_Process(void)
{
  uint8_t byte;
  CommandType command;
  uint32_t now;

  if (uart_rx_overflow != 0U)
  {
    uart_rx_overflow = 0U;
    CommandParser_Reset();
  }

  while (UART_RxQueue_Pop(&byte) != 0U)
  {
    command = CommandParser_PushByte(byte);
    if (command != COMMAND_NONE)
    {
      CommunicationFsm_HandleCommand(command);
    }
  }

  now = HAL_GetTick();
  if ((communication_state == COMM_WAIT_ACK) &&
      ((uint32_t)(now - last_packet_tick) >= ACK_TIMEOUT_MS))
  {
    UART_SendLastPacket();
    last_packet_tick = HAL_GetTick();
  }
}

static void CommunicationFsm_HandleCommand(CommandType command)
{
  int packet_length;

  if (communication_state == COMM_IDLE)
  {
    if (command != COMMAND_RST)
    {
      return;
    }

    /* Read once; every retry keeps this same ADC value. */
    last_adc_value = ADC_ReadValue();
    packet_length = snprintf(last_adc_packet,
                             sizeof(last_adc_packet),
                             "\r\n!ADC=%u#\r\n",
                             (unsigned int)last_adc_value);
    if ((packet_length <= 0) ||
        (packet_length >= (int)sizeof(last_adc_packet)))
    {
      return;
    }

    UART_SendLastPacket();
    last_packet_tick = HAL_GetTick();
    communication_state = COMM_WAIT_ACK;
    return;
  }

  if ((communication_state == COMM_WAIT_ACK) && (command == COMMAND_OK))
  {
    communication_state = COMM_IDLE;
  }
}

static uint8_t UART_RxQueue_Pop(uint8_t *byte)
{
  uint8_t tail = uart_rx_tail;

  if (tail == uart_rx_head)
  {
    return 0U;
  }

  *byte = uart_rx_queue[tail];
  uart_rx_tail = (uint8_t)((tail + 1U) % UART_RX_QUEUE_SIZE);
  return 1U;
}

static uint16_t ADC_ReadValue(void)
{
  uint16_t value;

  if (HAL_ADC_Start(&hadc1) != HAL_OK)
  {
    Error_Handler();
  }

  if (HAL_ADC_PollForConversion(&hadc1, 10U) != HAL_OK)
  {
    (void)HAL_ADC_Stop(&hadc1);
    Error_Handler();
  }

  value = (uint16_t)HAL_ADC_GetValue(&hadc1);

  if (HAL_ADC_Stop(&hadc1) != HAL_OK)
  {
    Error_Handler();
  }

  return value;
}

static void UART_SendLastPacket(void)
{
  size_t packet_length = strlen(last_adc_packet);

  if (packet_length > 0U)
  {
    (void)HAL_UART_Transmit(&huart2,
                            (uint8_t *)last_adc_packet,
                            (uint16_t)packet_length,
                            100U);
  }
}

/* Receive one byte at a time; leave parsing and protocol work to main context. */
void HAL_UART_RxCpltCallback(UART_HandleTypeDef *huart)
{
  if (huart->Instance == USART2)
  {
    uint8_t next = (uint8_t)((uart_rx_head + 1U) % UART_RX_QUEUE_SIZE);

    if (next != uart_rx_tail)
    {
      uart_rx_queue[uart_rx_head] = uart_rx_byte;
      uart_rx_head = next;
    }
    else
    {
      uart_rx_overflow = 1U;
    }

    (void)HAL_UART_Receive_IT(&huart2, &uart_rx_byte, 1U);
  }
}

void HAL_UART_ErrorCallback(UART_HandleTypeDef *huart)
{
  if (huart->Instance == USART2)
  {
    (void)HAL_UART_Receive_IT(&huart2, &uart_rx_byte, 1U);
  }
}