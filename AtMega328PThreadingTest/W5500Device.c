#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <avr/pgmspace.h>
#include <avr/interrupt.h>

#include "W5500_WizNet.h"

#include "Bits.h"
#include "Error.h"
#include "Math.h"
#include "Context.h"
#include "Io.h"
#include "SpiBusDevice.h"

#include "W5500Device.h"

typedef struct
{
    uint8_t reference_count;
    io_task_t *io_socket_tasks[8];
} w5500_device_instance_t;

typedef struct
{
    const __flash device_function_table_t *function_table;
    w5500_device_instance_t *instance;
} w5500_device_t;

static bool w5500_device_initialize(device_t *device, void *parameters);
static device_t *w5500_device_open(device_t *device, void *parameters);
static void w5500_device_close(device_t *device);
static bool w5500_device_info(const device_t *device, uint8_t *flags, uint16_t *size);
static bool w5500_device_ioctl(device_t *device, uint8_t command, void *data);
static bool is_udp_socket_data_available(w5500_device_t *device, w5500_device_ioctl_socket_receive_from_send_to_data_t *data, uint8_t socket);
static void read_udp_socket_data(w5500_device_t *device, w5500_device_ioctl_socket_receive_from_send_to_data_t *data, uint8_t socket);

static const __flash device_function_table_t w5500_device_function_table =
{
    .initialize = w5500_device_initialize,
    .open = w5500_device_open,
    .close = w5500_device_close,
    .read = NULL,
    .write = NULL,
    .info = w5500_device_info,
    .ioctl = w5500_device_ioctl
};

static w5500_device_t w5500_device_struct =
{
    .function_table = &w5500_device_function_table,
    .instance = NULL
};

device_t * const w5500_device = (device_t*) &w5500_device_struct;

static bool w5500_device_initialize(device_t *device_base, void *unused_parameters)
{
    // Perhaps take parameters to define the following

    // De-select the w5500 device
    bits_on(&PORTB, 1 << PORTB2);
    bits_on(&DDRB, 1 << DDB2);

    // Configure PD2 (INT0) as input with internal pull-up for active-low w5500 INTn
    bits_off(&DDRD, 1 << DDD2);
    bits_on(&PORTD, 1 << PORTD2);

    // Prepare for INT0 interrupts in active-low mode
    bits_off(&EICRA, (1 << ISC00) | (1 << ISC01));

    return true;
}

static device_t *w5500_device_open(device_t *device_base, void *unused_parameters)
{
    w5500_device_t *device = (w5500_device_t*) device_base;

    thread_lock();

    if (!device->instance)
    {
        device->instance = malloc(sizeof(w5500_device_instance_t));

        if (!device->instance)
        {
            thread_unlock();

            return NULL;
        }

        device->instance->reference_count = 1;
        memset(device->instance->io_socket_tasks, 0, sizeof((w5500_device_instance_t*) 0)->io_socket_tasks);
        
        bits_on(&EIMSK, 1 << INT0);
    }
    else
    {
        ++device->instance->reference_count;
    }

    thread_unlock();

    return device_base;
}

static void w5500_device_close(device_t *device_base)
{
    w5500_device_t *device = (w5500_device_t*) device_base;

    thread_lock();

    if (!device->instance)
    {
        thread_unlock();

        return;
    }

    if (!--device->instance->reference_count)
    {
        bits_off(&EIMSK, 1 << INT0);

        free(device->instance);
        device->instance = NULL;
    }

    thread_unlock();
}

static bool w5500_device_info(const device_t *device, uint8_t *flags, uint16_t *size)
{
    if (!device)
    {
        return false;
    }

    *flags = 0;
    *size = 0;

    return true;
}

static inline void select_w5500(void)
{
    bits_off(&PORTB, 1 << PORTB2);
}

static inline void deselect_w5500(void)
{
    bits_on(&PORTB, 1 << PORTB2);
}

__attribute__((unused))
static inline uint8_t receive_uint8(void)
{
    uint8_t b;

    device_ioctl(spi_bus_device, SPI_BUS_DEVICE_IOCTL_RECEIVE_UINT8, (void*) &b);
    
    return b;
}

__attribute__((unused))
static inline void receive_bytes(uint8_t *buffer, uint8_t count)
{
    spi_bus_device_ioctl_command_transfer_bytes_data_t data =
    {
        .buffer = buffer,
        .count = count
    };

    device_ioctl(spi_bus_device, SPI_BUS_DEVICE_IOCTL_RECEIVE_BYTES, (void*) &data);
}

__attribute__((unused))
static inline void discard_bytes(uint8_t count)
{
    device_ioctl(spi_bus_device, SPI_BUS_DEVICE_IOCTL_DISCARD_BYTES, (void*) (uintptr_t) count);
}

__attribute__((unused))
static uint16_t receive_uint16_little_endian(void)
{
    uint8_t buffer[sizeof(uint16_t)];

    receive_bytes(buffer, sizeof(buffer));

    return uint16_from_8(buffer[0], buffer[1]);
}

__attribute__((unused))
static uint16_t receive_uint16_big_endian(void)
{
    uint8_t buffer[sizeof(uint16_t)];

    receive_bytes(buffer, sizeof(buffer));
    
    return uint16_from_8(buffer[1], buffer[0]);
}

__attribute__((unused))
static void receive_uint32_little_endian(uint32_t *i)
{
    uint8_t buffer[sizeof(uint32_t)];

    receive_bytes(buffer, sizeof(buffer));
    
    *i = uint32_from_8(buffer[0], buffer[1], buffer[2], buffer[3]);
}

__attribute__((unused))
static void receive_uint32_big_endian(uint32_t *i)
{
    uint8_t buffer[sizeof(uint32_t)];

    receive_bytes(buffer, sizeof(buffer));
    
    *i = uint32_from_8(buffer[3], buffer[2], buffer[1], buffer[0]);
}

__attribute__((unused))
static inline void send_uint8(uint8_t i)
{
    device_ioctl(spi_bus_device, SPI_BUS_DEVICE_IOCTL_SEND_UINT8, (void*) (uintptr_t) i);
}

__attribute__((unused))
static inline void send_bytes(uint8_t *buffer, uint8_t count)
{
    spi_bus_device_ioctl_command_transfer_bytes_data_t data =
    {
        .buffer = buffer,
        .count = count
    };

    device_ioctl(spi_bus_device, SPI_BUS_DEVICE_IOCTL_SEND_BYTES, (void*) &data);
}

__attribute__((unused))
static void send_uint16_little_endian(uint16_t i)
{
    uint8_t buffer[sizeof(uint16_t)];
    
    buffer[0] = high_8_from_16(i);
    buffer[1] = low_8_from_16(i);
    
    send_bytes(buffer, (uint8_t) sizeof(buffer));
}

__attribute__((unused))
static void send_uint16_big_endian(uint16_t i)
{
    uint8_t buffer[sizeof(uint16_t)];

    buffer[0] = low_8_from_16(i);
    buffer[1] = high_8_from_16(i);
    
    send_bytes(buffer, (uint8_t) sizeof(buffer));
}

__attribute__((unused))
static void send_uint32_little_endian(uint32_t *i)
{
    uint8_t buffer[sizeof(uint32_t)];

    buffer[0] = high_8_from_32(*i);
    buffer[1] = high_mid_8_from_32(*i);
    buffer[2] = low_mid_8_from_32(*i);
    buffer[3] = low_8_from_32(*i);
    
    send_bytes(buffer, sizeof(buffer));
}

__attribute__((unused))
static void send_uint32_big_endian(uint32_t *i)
{
    uint8_t buffer[sizeof(uint32_t)];

    buffer[0] = low_8_from_32(*i);
    buffer[1] = low_mid_8_from_32(*i);
    buffer[2] = high_mid_8_from_32(*i);
    buffer[3] = high_8_from_32(*i);
    
    send_bytes(buffer, sizeof(buffer));
}

static void begin_command(uint16_t address, uint8_t control_byte)
{
    select_w5500();
    send_uint16_little_endian(address);
    send_uint8(control_byte);
}

static inline void end_command(void)
{
    deselect_w5500();
}

static bool startup(w5500_device_t *device, w5500_device_ioctl_startup_data_t *data)
{
    if (!data)
    {
        return false;
    }

    // Trigger software reset
    begin_command(W5500_REG_MR, W5500_CTRL_COMMON_WRITE);
    send_uint8(W5500_MR_RST);
    end_command();

    device_ioctl(spi_bus_device, SPI_BUS_DEVICE_IOCTL_SET_DUMMY_BYTE, (void*) (uintptr_t) 0xFF);

    uint8_t temp_byte;

    // Poll MR until bit 7 (RST) clears to 0
    do
    {
        begin_command(W5500_REG_MR, W5500_CTRL_COMMON_READ);
        temp_byte = receive_uint8();
        end_command();
    } while (temp_byte);

    // Get Version
    begin_command(W5500_REG_VERSIONR, W5500_CTRL_COMMON_READ);
    temp_byte = receive_uint8();
    end_command();

    if (temp_byte != 4)
    {
        return false;
    }

    // Set Gateway, Mask, MAC, and IP
    // Write four registers starting with Gateway
    begin_command(W5500_REG_GAR, W5500_CTRL_COMMON_WRITE);
    send_uint32_big_endian(&data->gateway_ip_address);
    send_uint32_big_endian(&data->subnet_mask);
    send_bytes(data->mac_address, 6);
    send_uint32_big_endian(&data->host_ip_address);
    end_command();

    // Enable global interrupts
    begin_command(W5500_REG_IMR, W5500_CTRL_COMMON_WRITE);
    send_uint8(W5500_IR_CONFLICT | W5500_IR_UNREACH | W5500_IR_PPPOE | W5500_IR_MP);
    end_command();

    // Enable socket interrupts
    begin_command(W5500_REG_SIMR, W5500_CTRL_COMMON_WRITE);
    send_uint8(0b11111111);
    end_command();

    return true;
}

static bool open_socket(w5500_device_t *device, uint8_t socket)
{
    if (socket < 1 || socket > 8)
    {
        return false;
    }
    
    --socket;
    
    thread_lock();

    if (device->instance->io_socket_tasks[socket])
    {
        thread_unlock();

        return false;
    }

    device->instance->io_socket_tasks[socket] = malloc(sizeof(io_task_t));

    thread_unlock();
    
    if (!device->instance->io_socket_tasks[socket])
    {
        return false;
    }

    device->instance->io_socket_tasks[socket]->status = 0;
    
    return true;
}

static bool bind_socket(w5500_device_t *device, w5500_device_ioctl_bind_socket_data_t *data)
{
    if (!data)
    {
        return false;
    }

    uint8_t socket = data->socket;
    
    if (socket < 1 || socket > 8)
    {
        return false;
    }
    
    --socket;
    
    cli();

    if (!device->instance->io_socket_tasks[socket])
    {
        sei();

        return false;
    }

    sei();

    uint8_t socket_register_write_control_byte = W5500_CTRL_SOCK_REG_WRITE(socket);

    // Configure socket for UDP
    begin_command(W5500_SN_MR, socket_register_write_control_byte);
    send_uint8(W5500_SN_MR_UDP);
    end_command();

    // Configure socket source port
    begin_command(W5500_SN_PORT, socket_register_write_control_byte);
    send_uint16_big_endian(data->port);
    end_command();

    // Open socket
    begin_command(W5500_SN_CR, socket_register_write_control_byte);
    send_uint8(W5500_SN_CR_OPEN);
    end_command();

    return true;
}

static bool close_socket(w5500_device_t *device, uint8_t socket)
{
    if (socket < 1 || socket > 8)
    {
        return false;
    }
    
    --socket;
    
    thread_lock();

    if (!device->instance->io_socket_tasks[socket])
    {
        thread_unlock();

        return false;
    }

    free(device->instance->io_socket_tasks[socket]);

    device->instance->io_socket_tasks[socket] = NULL;

    thread_unlock();

    // Close socket
    begin_command(W5500_SN_CR, W5500_CTRL_SOCK_REG_WRITE(socket));
    send_uint8(W5500_SN_CR_CLOSE);
    end_command();

    return true;
}

static bool receive_from(w5500_device_t *device, w5500_device_ioctl_socket_receive_from_send_to_data_t *data)
{
    if (!data)
    {
        return false;
    }

    if (!data->count || !data->buffer)
    {
        return false;
    }

    uint8_t socket = data->socket;
    
    if (socket < 1 || socket > 8)
    {
        return false;
    }
    
    --socket;
    
    cli();

    if (!device->instance->io_socket_tasks[socket])
    {
        sei();

        return false;
    }

    if (device->instance->io_socket_tasks[socket]->status)
    {
        exit(ERR_IO_WRITE_DUP);
    }

    device->instance->io_socket_tasks[socket]->status = IO_READ;

    EIMSK &= ~(1 << INT0);
    sei();

    if (!is_udp_socket_data_available(device, data, socket))
    {
        cli();
        EIMSK |= (1 << INT0);

        int result = io_dispatch(device->instance->io_socket_tasks[socket], data->timeout);

        sei();
        
        if (result == -1)
        {
            data->count = 0;
            
            return true;
        }
    }

    read_udp_socket_data(device, data, socket);

    device->instance->io_socket_tasks[socket]->status = IO_INACTIVE;
    
    EIMSK |= (1 << INT0);

    return true;
}

static bool is_udp_socket_data_available(w5500_device_t *device, w5500_device_ioctl_socket_receive_from_send_to_data_t *data, uint8_t socket)
{
    device->instance->io_socket_tasks[socket]->buffer = data->buffer;
    device->instance->io_socket_tasks[socket]->buffer_length = data->count;
    device->instance->io_socket_tasks[socket]->buffer_offset = 0;
    device->instance->io_socket_tasks[socket]->flags = data->flags;

    uint8_t socket_register_read_control_byte = W5500_CTRL_SOCK_REG_READ(socket);

    device_ioctl(spi_bus_device, SPI_BUS_DEVICE_IOCTL_SET_DUMMY_BYTE, (void*) (uintptr_t) 0xFF);

    // Get socket received byte count
    uint16_t previous_byte_count = 0xFFFF;
    uint16_t latest_byte_count;

    for (;;)
    {
        begin_command(W5500_SN_RX_RSR, socket_register_read_control_byte);
        latest_byte_count = receive_uint16_little_endian();
        end_command();
        
        if (latest_byte_count == 0 || latest_byte_count == previous_byte_count)
        {
            break;
        }

        previous_byte_count = latest_byte_count;
    }

    return latest_byte_count != 0;
}

static void read_udp_socket_data(w5500_device_t *device, w5500_device_ioctl_socket_receive_from_send_to_data_t *data, uint8_t socket)
{
    uint8_t socket_register_read_control_byte = W5500_CTRL_SOCK_REG_READ(socket);
    uint8_t socket_register_write_control_byte = W5500_CTRL_SOCK_REG_WRITE(socket);
    uint8_t socket_receive_read_control_byte = W5500_CTRL_SOCK_RX_READ(socket);

    device_ioctl(spi_bus_device, SPI_BUS_DEVICE_IOCTL_SET_DUMMY_BYTE, (void*) (uintptr_t) 0xFF);

    // Get socket read buffer offset
    uint16_t socket_buffer_offset;

    begin_command(W5500_SN_RX_RD, socket_register_read_control_byte);
    socket_buffer_offset = receive_uint16_little_endian();
    end_command();

    // Read packet header
    uint16_t payload_byte_count;

    begin_command(socket_buffer_offset, socket_receive_read_control_byte);
    receive_uint32_big_endian(&data->ip_address);
    data->port = receive_uint16_big_endian();
    payload_byte_count = receive_uint16_little_endian();
    end_command();

    data->count = (uint8_t) min_size(payload_byte_count, data->count);

    begin_command((socket_buffer_offset + 8), socket_receive_read_control_byte);
    receive_bytes(data->buffer, data->count);
    end_command();

    // Advance socket read buffer offset
    begin_command(W5500_SN_RX_RD, socket_register_write_control_byte);
    send_uint16_little_endian(socket_buffer_offset + 8 + payload_byte_count);
    end_command();

    // Mark the packet received
    uint8_t status_byte = W5500_SN_CR_RECV;

    begin_command(W5500_SN_CR, socket_register_write_control_byte);
    send_uint8(status_byte);
    end_command();

    // Wait for received state updated
    do
    {
        begin_command(W5500_SN_CR, socket_register_read_control_byte);
        status_byte = receive_uint8();
        end_command();
    } while (status_byte);
}

static bool send_to(w5500_device_t *device, w5500_device_ioctl_socket_receive_from_send_to_data_t *data)
{
    if (!data)
    {
        return false;
    }

    if (!data->count || !data->buffer)
    {
        return false;
    }

    uint8_t socket = data->socket;
    
    if (socket < 1 || socket > 8)
    {
        return false;
    }
    
    --socket;
    
    cli();

    if (!device->instance->io_socket_tasks[socket])
    {
        sei();

        return false;
    }

    if (device->instance->io_socket_tasks[socket]->status)
    {
        exit(ERR_IO_WRITE_DUP);
    }

    device->instance->io_socket_tasks[socket]->status = IO_WRITE;

    EIMSK &= ~(1 << INT0);
    sei();

    device->instance->io_socket_tasks[socket]->buffer = data->buffer;
    device->instance->io_socket_tasks[socket]->buffer_length = data->count;
    device->instance->io_socket_tasks[socket]->buffer_offset = 0;

    uint8_t socket_register_read_control_byte = W5500_CTRL_SOCK_REG_READ(socket);
    uint8_t socket_register_write_control_byte = W5500_CTRL_SOCK_REG_WRITE(socket);
    uint8_t socket_transmit_write_control_byte = W5500_CTRL_SOCK_TX_WRITE(socket);

    // Set destination IP and Port
    begin_command(W5500_SN_DIPR, socket_register_write_control_byte);
    send_uint32_big_endian(&data->ip_address);
    send_uint16_big_endian(data->port);
    end_command();

    uint16_t socket_buffer_offset;

    device_ioctl(spi_bus_device, SPI_BUS_DEVICE_IOCTL_SET_DUMMY_BYTE, (void*) (uintptr_t) 0xFF);

    // Get socket transmit buffer offset
    begin_command(W5500_SN_TX_WR, socket_register_read_control_byte);
    socket_buffer_offset = receive_uint16_little_endian();
    end_command();

    // Write packet payload
    begin_command(socket_buffer_offset, socket_transmit_write_control_byte);
    send_bytes(data->buffer, data->count);
    end_command();

    // Advance socket transmit buffer offset
    begin_command(W5500_SN_TX_WR, socket_register_write_control_byte);
    send_uint16_little_endian(socket_buffer_offset + data->count);
    end_command();

    // Send the packet
    uint8_t status_byte = W5500_SN_CR_SEND;

    begin_command(W5500_SN_CR, socket_register_write_control_byte);
    send_uint8(status_byte);
    end_command();

    // Wait for packet acceptance
    do
    {
        begin_command(W5500_SN_CR, socket_register_read_control_byte);
        status_byte = receive_uint8();
        end_command();
    } while (status_byte);

    cli();

    EIMSK |= (1 << INT0);

    io_dispatch(device->instance->io_socket_tasks[socket], 0);

    sei();

    return true;
}

static bool w5500_device_ioctl(device_t *device_base, uint8_t command, void *data)
{
    w5500_device_t *device = (w5500_device_t*) device_base;

    if (!device)
    {
        return false;
    }

    if (!device->instance)
    {
        return false;
    }

    switch (command)
    {
        case W5500_DEVICE_IOCTL_STARTUP:
            return startup(device, (w5500_device_ioctl_startup_data_t*) data);
        case W5500_DEVICE_IOCTL_OPEN_SOCKET:
            return open_socket(device, (uint8_t) (uintptr_t) data);
        case W5500_DEVICE_IOCTL_BIND_SOCKET:
            return bind_socket(device, (w5500_device_ioctl_bind_socket_data_t*) data);
        case W5500_DEVICE_IOCTL_CLOSE_SOCKET:
            return close_socket(device, (uint8_t) (uintptr_t) data);
        case W5500_DEVICE_IOCTL_SOCKET_RECEIVE_FROM:
            return receive_from(device, (w5500_device_ioctl_socket_receive_from_send_to_data_t*) data);
        case W5500_DEVICE_IOCTL_SOCKET_SEND_TO:
            return send_to(device, (w5500_device_ioctl_socket_receive_from_send_to_data_t*) data);
    }

    return false;
}

static void isr_kernel_task(void* v)
{
    device_ioctl(spi_bus_device, SPI_BUS_DEVICE_IOCTL_SET_DUMMY_BYTE, (void*) (uintptr_t) 0xFF);

    // Ask for active global interrupts and sockets with active interrupts
    uint8_t interrupts;
    uint8_t socket_interrupt_flags;

    begin_command(W5500_REG_IR, W5500_CTRL_COMMON_READ);
    interrupts = receive_uint8();
    discard_bytes(1);
    socket_interrupt_flags = receive_uint8();
    end_command();

    if (interrupts)
    {
        // Clear all observed global interrupts
        begin_command(W5500_REG_IR, W5500_CTRL_COMMON_WRITE);
        send_uint8(interrupts);
        end_command();
    }
            
    // Analyze global interrupts here

    for (uint8_t socket = 0; socket_interrupt_flags && socket < 8; ++socket)
    {
        if (!(socket_interrupt_flags & (1 << socket)))
        {
            continue;
        }

        uint8_t socket_register_read_control_byte = W5500_CTRL_SOCK_REG_READ(socket);
        uint8_t socket_register_write_control_byte = W5500_CTRL_SOCK_REG_WRITE(socket);

        // Ask for active socket interrupts
        begin_command(W5500_SN_IR, socket_register_read_control_byte);
        interrupts = receive_uint8();
        end_command();

        // Clear all observed socket interrupts
        begin_command(W5500_SN_IR, socket_register_write_control_byte);
        send_uint8(interrupts);
        end_command();

        if (interrupts & W5500_SN_IR_SENDOK)
        {
            w5500_device_struct.instance->io_socket_tasks[socket]->buffer_offset = w5500_device_struct.instance->io_socket_tasks[socket]->buffer_length;

            cli();

            thread_queue(w5500_device_struct.instance->io_socket_tasks[socket]->thread_id);
           
            sei();
        }
        else if ((interrupts & W5500_SN_IR_TIMEOUT) && w5500_device_struct.instance->io_socket_tasks[socket]->status != IO_INACTIVE)
        {
            cli();
            
            thread_queue(w5500_device_struct.instance->io_socket_tasks[socket]->thread_id);
            
            sei();
        }
        
        if ((interrupts & W5500_SN_IR_RECV) && w5500_device_struct.instance->io_socket_tasks[socket]->status == IO_READ)
        {
            // Non-zero value differentiates this result from a timeout.
            // Actual data transfer happens in the blocked thread upon dispatch.
            w5500_device_struct.instance->io_socket_tasks[socket]->buffer_offset = 1;

            cli();
            
            thread_queue(w5500_device_struct.instance->io_socket_tasks[socket]->thread_id);
            
            sei();
        }
    }

    bits_on(&EIMSK, 1 << INT0);
}

__attribute__((naked))
void w5500_isr(void)
{
    SAVE_FIRST_HALF_CONTEXT();

    bits_off(&EIMSK, 1 << INT0);

    thread_post_kernel_task_from_isr(isr_kernel_task, NULL);

    JUMP(isr_common_epilogue);
}

__attribute__((naked))
ISR(INT0_vect)
{
    w5500_isr();

    reti();
}
