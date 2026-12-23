#pragma once

#define W5500_DEVICE_IOCTL_STARTUP 1
#define W5500_DEVICE_IOCTL_OPEN_SOCKET 10
#define W5500_DEVICE_IOCTL_BIND_SOCKET 11
#define W5500_DEVICE_IOCTL_CLOSE_SOCKET 12
#define W5500_DEVICE_IOCTL_SOCKET_RECEIVE_FROM 13
#define W5500_DEVICE_IOCTL_SOCKET_SEND_TO 14

typedef struct
{
    uint8_t mac_address[6];
    uint32_t host_ip_address;
    uint32_t subnet_mask;
    uint32_t gateway_ip_address;
} w5500_device_ioctl_startup_data_t;

typedef struct
{
    uint8_t flags;
} w5500_device_ioctl_open_socket_data_t;

typedef struct
{
    uint8_t socket;
    uint16_t port;
} w5500_device_ioctl_bind_socket_data_t;

typedef struct
{
    uint8_t socket;
    uint32_t ip_address;
    uint16_t port;
    uint8_t count;
    uint8_t flags;
    uint16_t timeout;
    uint8_t *buffer;
} w5500_device_ioctl_socket_receive_from_send_to_data_t;

extern device_t * const w5500_device;
