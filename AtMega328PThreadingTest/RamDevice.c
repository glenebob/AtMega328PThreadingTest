#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <avr/pgmspace.h>

#include "Types.h"
#include "Io.h"

static size_t ram_device_read(device_t *device, uint16_t offset, uint8_t *buffer, uint8_t count, uint16_t timeout);
static size_t ram_device_write(device_t *device, uint16_t offset, const uint8_t *buffer, uint8_t count, uint16_t timeout);
static bool ram_device_info(const device_t *device, uint8_t *flags, uint16_t *size);

static const __flash device_function_table_t w5500_device_function_table =
{
    .initialize = NULL,
    .open = NULL,
    .close = NULL,
    .read = ram_device_read,
    .write = ram_device_write,
    .info = ram_device_info,
    .ioctl = NULL
};

static const device_t ram_device_struct =
{
    .function_table = &w5500_device_function_table
};

device_t * const ram_device = (device_t*) &ram_device_struct;

static bool ram_device_info(const device_t *device, uint8_t *flags, uint16_t *size)
{
    if (!device)
    {
        return false;
    }

    *flags = DEVICE_READ | DEVICE_WRITE | DEVICE_SEEK;
    *size = (uint16_t) RAMEND + 1;

    return true;
}

static size_t ram_device_read(device_t *device, uint16_t offset, uint8_t *buffer, uint8_t count, uint16_t timeout)
{
    if (!device)
    {
        return -1;
    }

    if (offset > RAMEND)
    {
        return 0;
    }

    if (offset + count > (uint16_t) RAMEND + 1)
    {
        count = (uint16_t) RAMEND + 1 - offset;
    }

    memcpy(buffer, (void*) offset, count);

    return count;
}

static size_t ram_device_write(device_t *device, uint16_t offset, const uint8_t *buffer, uint8_t count, uint16_t timeout)
{
    if (!device)
    {
        return -1;
    }

    if (offset > RAMEND)
    {
        return 0;
    }

    if (offset + count > (uint16_t) RAMEND + 1)
    {
        count = (uint16_t) RAMEND + 1 - offset;
    }

    memcpy((void*) offset, buffer, count);

    return count;
}
