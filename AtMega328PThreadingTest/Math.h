#pragma once

#include <stdint.h>

static inline size_t min_size(size_t x, size_t y)
{
    return (x < y) ? x : y;
}

static inline size_t max_size(size_t x, size_t y)
{
    return (x < y) ? y : x;
}

static inline uint8_t high_8_from_16(uint16_t i)
{
    return (uint8_t) ((i >> 8) & 0xFF);
}

static inline uint8_t low_8_from_16(uint16_t i)
{
    return (uint8_t) (i & 0xFF);
}

static inline uint8_t high_8_from_32(uint32_t i)
{
    return (uint8_t) ((i >> 24) & 0xFF);
}

static inline uint8_t high_mid_8_from_32(uint32_t i)
{
    return (uint8_t) ((i >> 16) & 0xFF);
}

static inline uint8_t low_mid_8_from_32(uint32_t i)
{
    return (uint8_t) ((i >> 8) & 0xFF);
}

static inline uint8_t low_8_from_32(uint32_t i)
{
    return (uint8_t) (i & 0xFF);
}

static inline uint32_t uint16_from_8(uint8_t byte1, uint8_t byte2)
{
    return (uint32_t)
        ((uint32_t) byte1 << 8) |
        byte2;
}

static inline uint32_t uint32_from_8(uint8_t byte1, uint8_t byte2, uint8_t byte3, uint8_t byte4)
{
    return (uint32_t)
        ((uint32_t) byte1 << 24) |
        ((uint32_t) byte2 << 16) |
        ((uint32_t) byte3 << 8) |
        byte4;
}
