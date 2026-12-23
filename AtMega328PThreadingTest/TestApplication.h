#pragma once

#include <avr/sleep.h>

#include "UartDevice.h"

#define THREAD_USER_COUNT 4
#define TASK_COUNT 2

//#define UART_BAUD 9600
//#define UART_BAUD 62500
//#define UART_BAUD 125000
#define UART_BAUD 250000

#define UART_FLAGS 0

#define SLEEP_CPU() sleep_cpu()
