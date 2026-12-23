#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdbool.h>

#include <avr/interrupt.h>
#include <avr/io.h>
#include <avr/pgmspace.h>

#include "Types.h"
#include "Bits.h"
#include "Error.h"
#include "Io.h"

#include "SpiBusDevice.h"

typedef struct
{
    const __flash device_function_table_t *function_table;
    uint8_t current_dummy_byte;
} spi_bus_device_t;

static bool spi_bus_device_initialize(device_t *device, void *unused_parameters);
static bool spi_bus_device_info(const device_t *device, uint8_t *flags, uint16_t *size);
static bool spi_bus_device_ioctl(device_t *device, uint8_t command, void *data);

static const __flash device_function_table_t spi_bus_device_function_table =
{
    .initialize = spi_bus_device_initialize,
    .open = NULL,
    .close = NULL,
    .read = NULL,
    .write = NULL,
    .info = spi_bus_device_info,
    .ioctl = spi_bus_device_ioctl
};

static spi_bus_device_t spi_bus_device_struct =
{
    .function_table = &spi_bus_device_function_table
};

device_t * const spi_bus_device = (device_t*) &spi_bus_device_struct;

static bool spi_bus_device_initialize(device_t *device_base, void *unused_parameters)
{
    // Perhaps take parameters to define the following

    // Configure pins:
    //    PB2 (SS) MUST be an output so the SPI hardware stays in Master mode.
    //    PB3 (MOSI) and PB5 (SCK) are outputs; PB4 (MISO) remains an input.
    bits_on(&DDRB, (1 << DDB2) | (1 << DDB3) | (1 << DDB5));
    bits_off(&DDRB, 1 << DDB4);
    
    // Enable SPI (SPE) in Master mode, 4 MHZ
    SPCR = (1 << SPE) | (1 << MSTR);
    bits_off(&SPSR, 1 << SPI2X);

    return true;
}

static bool spi_bus_device_info(const device_t *device, uint8_t *flags, uint16_t *size)
{
    if (!device)
    {
        return false;
    }

    *flags = DEVICE_READ | DEVICE_WRITE;
    *size = 0;

    return true;
}

static void device_set_dummy_byte(uint8_t b)
{
    spi_bus_device_struct.current_dummy_byte = b;
}

static uint8_t device_receive_uint8_internal(void)
{
    SPDR = spi_bus_device_struct.current_dummy_byte;
    
    while (!(SPSR & (1 << SPIF)));
    
    return SPDR;
}

static void device_receive_uint8(uint8_t *i)
{
    *i = device_receive_uint8_internal();
}

static void device_receive_bytes(spi_bus_device_ioctl_command_transfer_bytes_data_t *data)
{
    for (uint8_t i = 0; i < data->count; ++i)
    {
        data->buffer[i] = device_receive_uint8_internal();
    }
}

static void device_discard_bytes(uint8_t count)
{
    while (count--)
    {
        device_receive_uint8_internal();
    }
}

static void device_send_uint8(uint8_t i)
{
    SPDR = i;
        
    while (!(SPSR & (1 << SPIF)));
        
    SPDR;
}

static void device_send_bytes(spi_bus_device_ioctl_command_transfer_bytes_data_t *data)
{
    for (uint8_t i = 0; i < data->count; ++i)
    {
        device_send_uint8(data->buffer[i]);
    }
}

static bool spi_bus_device_ioctl(device_t *device_base, uint8_t command, void *data)
{
    spi_bus_device_t *device = (spi_bus_device_t*) device_base;
    
    if (!device)
    {
        return false;
    }

    switch (command)
    {
        case SPI_BUS_DEVICE_IOCTL_SET_DUMMY_BYTE:
            device_set_dummy_byte((uint8_t) (uintptr_t) data);
            return true;
        case SPI_BUS_DEVICE_IOCTL_RECEIVE_UINT8:
            device_receive_uint8((uint8_t*) data);
            return true;
        case SPI_BUS_DEVICE_IOCTL_RECEIVE_BYTES:
            device_receive_bytes((spi_bus_device_ioctl_command_transfer_bytes_data_t*) data);
            return true;
        case SPI_BUS_DEVICE_IOCTL_DISCARD_BYTES:
            device_discard_bytes((uint8_t) (uintptr_t) data);
            return true;
        case SPI_BUS_DEVICE_IOCTL_SEND_UINT8:
            device_send_uint8((uint8_t) (uintptr_t) data);
            return true;
        case SPI_BUS_DEVICE_IOCTL_SEND_BYTES:
            device_send_bytes((spi_bus_device_ioctl_command_transfer_bytes_data_t*) data);
            return true;
    }
    
    return false;
}
