#pragma once

#define BIT0 0b00000001
#define BIT1 0b00000010
#define BIT2 0b00000100
#define BIT3 0b00001000
#define BIT4 0b00010000
#define BIT5 0b00100000
#define BIT6 0b01000000
#define BIT7 0b10000000

inline void bits_on(volatile uint8_t *b, uint8_t mask)
{
    *b |= mask;
}

inline void bits_off(volatile uint8_t *b, uint8_t mask)
{
    *b &= ~mask;
}
