#pragma once

#define SPI_BUS_DEVICE_IOCTL_SET_DUMMY_BYTE 1
#define SPI_BUS_DEVICE_IOCTL_RECEIVE_UINT8 2
#define SPI_BUS_DEVICE_IOCTL_RECEIVE_BYTES 3
#define SPI_BUS_DEVICE_IOCTL_DISCARD_BYTES 4
#define SPI_BUS_DEVICE_IOCTL_SEND_UINT8 5
#define SPI_BUS_DEVICE_IOCTL_SEND_BYTES 6

typedef struct
{
    uint8_t *buffer;
    uint8_t count;
} spi_bus_device_ioctl_command_transfer_bytes_data_t;

extern device_t * const spi_bus_device;
