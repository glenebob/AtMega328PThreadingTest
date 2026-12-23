#include <stdint.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <math.h>
#include <stddef.h>
#include <stdbool.h>

#include <avr/io.h>
#include <avr/pgmspace.h>
#include <avr/interrupt.h>

#include "W5500_WizNet.h"

#include "Types.h"
#include "Error.h"
#include "Bits.h"
#include "Math.h"
#include "Thread.h"
#include "UartDevice.h"
#include "Mutex.h"
#include "Event.h"
#include "Io.h"
#include "EepromDevice.h"
#include "NullDevice.h"
#include "FlashDevice.h"
#include "RamDevice.h"
#include "SpiBusDevice.h"
#include "w5500Device.h"
#include "File.h"

static const __flash char string_iterations[] = "%s: Iterations: %lu, Read: %lu, Write: %lu, Idle Spins: %lu\n";

static const __flash char string_wheee[] =
    "Begin big single write\n"
    "Wheeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeee\n"
    "eeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeee!\n"
    "End big single write\n";

mutex_t io_mutex;
event_t test_event;

void thread_root_entry(void*);
void thread_3_entry(void*);
void thread_4_entry(void*);
void thread_5_entry(void*);
void test_kernel_task(void *unused_arguments);

extern uint8_t _end;

device_t *spi_device;

FILE *null_file;
FILE *zero_file;
FILE *eeprom_file;
FILE *flash_file;
FILE *ram_file;

uint8_t ram_file_buffer[32];

static uint16_t htons_temp(uint16_t i)
{
    return
        (uint16_t) (i << 8) |
        (uint16_t) (i >> 8);
}

__attribute__((OS_main))
int main(void)
{
    for (uint8_t *address = &_end; address <= (uint8_t*) 0x08FD; ++address)
    {
        *address = 0;
    }

/*
    static const __flash char string_main[] = "Main!";

    char status[sizeof(string_main) - 1];

    memcpy_P(status, string_main, sizeof(status));
*/

    bits_off(&PORTB, 1 << PORTB0);
    bits_on(&DDRB, 1 << DDB0);

    thread_kernel_entry(thread_root_entry);

    exit(ERR_KERNEL_THREAD_RETURNED);
}

__attribute__((OS_task))
void thread_root_entry(void *unused_arguments)
{
/*
    static const __flash char string_root[] = "Root!";

    char status[sizeof(string_root) - 1];

    memcpy_P(status, string_root, sizeof(status));
*/

    memcpy_P(__malloc_heap_end - 12, PSTR("<malloc end>"), 12);

    uart_initialize(UART_BAUD, UART_FLAGS);
    stdio_initialize((device_t*) uart_device);

    device_initialize(w5500_device, NULL);
    device_initialize(spi_bus_device, NULL);

    device_open(w5500_device, NULL);

    mutex_initialize(&io_mutex);
    event_initialize(&test_event, EVENT_AUTO_RESET);

    w5500_device_ioctl_startup_data_t w5500_startup_data =
    {
        .mac_address = { 0x02, 0x08, 0xDC, 0x01, 0x02, 0x03 },
        .gateway_ip_address = uint32_from_8(1, 2, 168, 192),
        .host_ip_address = uint32_from_8(2, 2, 168, 192),
        .subnet_mask = uint32_from_8(0, 255, 255, 255)


/*
        .gateway_ip_address = uint32_from_8(192, 168, 2, 1),
        .host_ip_address = uint32_from_8(192, 168, 2, 2),
        .subnet_mask = uint32_from_8(255, 255, 255, 0)
*/
    };

    device_ioctl(w5500_device, W5500_DEVICE_IOCTL_STARTUP, &w5500_startup_data);
    device_ioctl(w5500_device, W5500_DEVICE_IOCTL_OPEN_SOCKET, (void*) 1);

    w5500_device_ioctl_bind_socket_data_t w5500_bind_data =
    {
        .socket = 1,
        .port = htons_temp(49000)
    };

    device_ioctl(w5500_device, W5500_DEVICE_IOCTL_BIND_SOCKET, &w5500_bind_data);

    null_file = create_file(null_device);
    zero_file = create_file(zero_device);
    flash_file = create_file(flash_device);
    ram_file = create_file(ram_device);
    eeprom_file = create_file(eeprom_device);

    fseek(ram_file, (uint16_t) ram_file_buffer, SEEK_SET);

    FILE *e2 = create_file((device_t*) eeprom_device);
    FILE *e3 = create_file((device_t*) eeprom_device);
    FILE *e4 = create_file((device_t*) eeprom_device);

    fclose(e2);
    fclose(e3);
    fclose(e4);
    fclose(eeprom_file);
    eeprom_file = create_file((device_t*) eeprom_device);

    setvbuf(eeprom_file, NULL, 0, 10);

    for (int i = 0; i <= E2END; ++i)
    {
        fputc(0xFF, eeprom_file);
    }

    fseek(eeprom_file, 0, SEEK_SET);

    fgetc(null_file);
    fputc(5, null_file);
    fgetc(zero_file);
    fputc(5, zero_file);

    fprintf_P(eeprom_file, PSTR("Here we go!\n"));
    fflush(eeprom_file);
    fseek(eeprom_file, 0, SEEK_SET);

    fprintf_P(ram_file, PSTR("Here we go!\n"));
    fseek(ram_file, (uint16_t) ram_file_buffer, SEEK_SET);

    uint8_t socket_buffer[11];
    w5500_device_ioctl_socket_receive_from_send_to_data_t w5500_send_to_data;

    w5500_send_to_data.socket = 1;
    w5500_send_to_data.ip_address = uint32_from_8(1, 2, 168, 192);
    w5500_send_to_data.port = htons_temp(49000);
    w5500_send_to_data.count = 11;
    w5500_send_to_data.buffer = socket_buffer;

    memcpy_P(w5500_send_to_data.buffer, PSTR("Here we go!"), 11);

    device_ioctl(w5500_device, W5500_DEVICE_IOCTL_SOCKET_SEND_TO, &w5500_send_to_data);

    thread_lock();
    uint8_t *buffer = malloc(32);
    uint16_t remaining = 0x8000;
    thread_unlock();

    while (remaining)
    {
        uint16_t bytes_read = fread(buffer, 1, min_size(32, remaining), flash_file);
        remaining -= bytes_read;
    }

    thread_lock();
    free(buffer);
    thread_unlock();

    printf("\n");

    for (int i = 0; i < 60; ++i)
    {
        printf(".");
        fflush(stdout);
        thread_sleep(5);
    }

    printf_P(PSTR(" Let's go!\n"));

    thread_create(thread_3_entry, NULL, true);
    thread_create(thread_4_entry, NULL, true);

    thread_sleep(500);

    mutex_lock(&io_mutex);
    printf_P(PSTR("Thread Root: Triggering event...\n"));
    mutex_unlock(&io_mutex);

    event_trigger(&test_event);

    for (;;)
    {
        thread_sleep(123);

        PINB = (1 << PINB0);
    }
}

__attribute__((OS_task))
void thread_3_entry(void *unused_arguments)
{
/*
    static const __flash char string_thread_3[] = "Thread 3!";

    const size_t sizeof_status = sizeof(string_thread_3) - 1;

    char status[sizeof_status];

    memcpy_P(status, string_thread_3, sizeof_status);
*/

    mutex_lock(&io_mutex);
    printf_P(PSTR("Thread 3: Waiting for event...\n"));
    mutex_unlock(&io_mutex);

    event_wait(&test_event);

    mutex_lock(&io_mutex);
    printf_P(PSTR("Thread 3: Event triggered!\n"));
    mutex_unlock(&io_mutex);

    thread_create(thread_5_entry, NULL, true);

    thread_sleep(1000);

    while (current_thread_priority == 1);

    mutex_lock(&io_mutex);
    printf_P(PSTR("Thread 3: Triggering event!\n"));
    mutex_unlock(&io_mutex);

    event_trigger(&test_event);

    for (;;)
    {
        thread_sleep(150);

        PINB = (1 << PINB0);
    }
}

__attribute__((OS_task))
void thread_4_entry(void *unused_arguments)
{
/*
    static const __flash char string_thread_4[] = "Thread 4!";

    static volatile bool trueFlag = true;

    char status[sizeof(string_thread_4) - 1];

    memcpy_P(status, string_thread_4, sizeof(status));
*/

    stdin_set_getchar_timeout(5000);

    mutex_lock(&io_mutex);
    printf_P(PSTR("Thread 4: Waiting for event...\n"));
    mutex_unlock(&io_mutex);

    event_wait(&test_event);

    mutex_lock(&io_mutex);
    printf_P(PSTR("Thread 4: Event triggered!\n"));
    mutex_unlock(&io_mutex);

    thread_sleep(1000);

    uint32_t read_count = 0;
    uint32_t write_count = 0;
    char line_buffer[16];
    int length;

    for (uint32_t i = 0; ; ++i)
    {
        if ((i % 9) == 0)
        {
            thread_sleep(1000);

            mutex_lock(&io_mutex);
            printf_P(PSTR("Allocate, copy, print, and free %u bytes...\n"), sizeof(string_wheee));

            uint8_t *dynamic = malloc(sizeof(string_wheee));
            mutex_unlock(&io_mutex);

            if (!dynamic)
            {
                exit(ERR_MALLOC_FAILED);
            }

            memcpy_P(dynamic, string_wheee, sizeof(string_wheee));

            mutex_lock(&io_mutex);
            fwrite(dynamic, sizeof(uint8_t), sizeof(string_wheee), stdout);
            mutex_unlock(&io_mutex);

            memset(dynamic, '/', sizeof(string_wheee));

            thread_lock();
            free(dynamic);
            thread_unlock();

            thread_sleep(1000);

            mutex_lock(&io_mutex);
            length = printf_P(string_iterations, "Thread 4", i, read_count, write_count, idle_spin_count);
            printf_P(PSTR("Now what say ye? >"));
            fflush(stdout);

            if (fgets(line_buffer, sizeof(line_buffer), stdin) == NULL)
            {
                printf_P(PSTR("\n<read timeout>\n"));
            }
            else
            {
                length = strlen(line_buffer);
                
                read_count += length;

                printf_P(PSTR("\nSaid ye: %s"), line_buffer);
                
                if (line_buffer[length - 1] != '\n')
                {
                    printf_P(PSTR(" <buffer overflow>\n"));
                }
            }

            mutex_unlock(&io_mutex);

            thread_sleep(1000);

            mutex_lock(&io_mutex);
            printf_P(PSTR("Thread 4: Waiting for event...\n"));
            mutex_unlock(&io_mutex);

            event_wait(&test_event);

            mutex_lock(&io_mutex);
            printf_P(PSTR("Thread 4: Event triggered!\n"));
            mutex_unlock(&io_mutex);

            mutex_lock(&io_mutex);

            uint8_t socket_buffer[9];
            w5500_device_ioctl_socket_receive_from_send_to_data_t w5500_send_to_data;

            w5500_send_to_data.socket = 1;
            w5500_send_to_data.ip_address = uint32_from_8(1, 2, 168, 192);
            w5500_send_to_data.port = htons_temp(49000);
            w5500_send_to_data.count = 9;
            w5500_send_to_data.buffer = socket_buffer;

            memcpy_P(w5500_send_to_data.buffer, PSTR("Thread 4!"), 9);

            device_ioctl(w5500_device, W5500_DEVICE_IOCTL_SOCKET_SEND_TO, &w5500_send_to_data);

            mutex_unlock(&io_mutex);
        }

        mutex_lock(&io_mutex);
        fprintf_P(eeprom_file, PSTR("%s: Iterations: %lu\n"), "Thread 4", i);
        fflush(eeprom_file);
        fseek(eeprom_file, 0, SEEK_SET);
        mutex_unlock(&io_mutex);

        mutex_lock(&io_mutex);
        fprintf_P(ram_file, PSTR("%s: Iterations: %lu\n"), "Thread 4", i);
        fseek(ram_file, (uint16_t) ram_file_buffer, SEEK_SET);
        mutex_unlock(&io_mutex);

        mutex_lock(&io_mutex);
        length = printf_P(string_iterations, "Thread 4", i, read_count, write_count, idle_spin_count);
        mutex_unlock(&io_mutex);

        write_count += length;

        thread_sleep(250);
    }
}

static volatile uint32_t j;

__attribute__((OS_task))
void thread_5_entry(void *unused_arguments)
{
/*
    static const __flash char string_thread_5[] = "Thread 5!";

    static volatile bool trueFlag = true;

    char status[sizeof(string_thread_5) - 1];

    memcpy_P(status, string_thread_5, sizeof(status));
*/

    uint32_t read_count = 0;
    uint32_t write_count = 0;
    int length;
    char line_buffer[32];

    int multiply1;
    int multiply2;
    int multiply3;

    for (uint32_t i = 0; ; ++i)
    {
        for (j = 0; j < 30000; ++j)
        {
            multiply1 = rand();
            multiply2 = rand();
            multiply3 = multiply1 * multiply2;
        }

        do
        {
            multiply1 = rand();
            multiply2 = rand();
            multiply3 = multiply1 * multiply2;

            thread_sleep(5);
        }
        while ((uint32_t) multiply3 > 500);

        mutex_lock(&io_mutex);
        mutex_lock(&io_mutex);
        mutex_lock(&io_mutex);
        mutex_lock(&io_mutex);

        length = printf_P(string_iterations, "Thread 5", i, read_count, write_count, idle_spin_count);

        mutex_unlock(&io_mutex);
        mutex_unlock(&io_mutex);
        mutex_unlock(&io_mutex);
        mutex_unlock(&io_mutex);

        write_count += length;

        thread_sleep(250);

        mutex_lock(&io_mutex);
        printf_P(PSTR("Thread 5: Triggering event...\n"));
        mutex_unlock(&io_mutex);

        event_trigger(&test_event);

        mutex_lock(&io_mutex);
        fgets(line_buffer, sizeof(line_buffer), eeprom_file);
        fseek(eeprom_file, 0, SEEK_SET);
        printf_P(PSTR("Thread 5: Read from eeprom file: %s"), line_buffer);
        mutex_unlock(&io_mutex);

        mutex_lock(&io_mutex);
        fgets(line_buffer, sizeof(line_buffer), ram_file);
        fseek(ram_file, (uint16_t) ram_file_buffer, SEEK_SET);
        printf_P(PSTR("Thread 5: Read from ram file: %s"), line_buffer);
        mutex_unlock(&io_mutex);

        mutex_lock(&io_mutex);
        w5500_device_ioctl_socket_receive_from_send_to_data_t w5500_receive_from_send_to_data;

        w5500_receive_from_send_to_data.socket = 1;
        w5500_receive_from_send_to_data.ip_address = uint32_from_8(1, 2, 168, 192);
        w5500_receive_from_send_to_data.port = htons_temp(49000);
        w5500_receive_from_send_to_data.count = 9;
        w5500_receive_from_send_to_data.buffer = (uint8_t*) line_buffer;

        memcpy_P(w5500_receive_from_send_to_data.buffer, PSTR("Thread 5!"), 9);

        device_ioctl(w5500_device, W5500_DEVICE_IOCTL_SOCKET_SEND_TO, &w5500_receive_from_send_to_data);
        mutex_unlock(&io_mutex);

        mutex_lock(&io_mutex);
        printf_P(PSTR("Now what say ye ole' UDP? >"), line_buffer);
        fflush(stdout);

        w5500_receive_from_send_to_data.socket = 1;
        w5500_receive_from_send_to_data.count = sizeof(line_buffer);
        w5500_receive_from_send_to_data.timeout = 5000;
        w5500_receive_from_send_to_data.buffer = (uint8_t*) line_buffer;

        device_ioctl(w5500_device, W5500_DEVICE_IOCTL_SOCKET_RECEIVE_FROM, &w5500_receive_from_send_to_data);

        if (!w5500_receive_from_send_to_data.count)
        {
            printf_P(PSTR("\n<read timeout>\n"));
        }
        else
        {
            uint8_t bytes_read = min_size(w5500_receive_from_send_to_data.count, sizeof(line_buffer));

            read_count += bytes_read;

            printf_P(
                PSTR("\nSaid ye ole' UDP from %u.%u.%u.%u:%u: "),
                low_8_from_32(w5500_receive_from_send_to_data.ip_address), low_mid_8_from_32(w5500_receive_from_send_to_data.ip_address),
                high_mid_8_from_32(w5500_receive_from_send_to_data.ip_address), high_8_from_32(w5500_receive_from_send_to_data.ip_address),
                htons_temp(w5500_receive_from_send_to_data.port)
            );

            fwrite(w5500_receive_from_send_to_data.buffer, sizeof(uint8_t), bytes_read, stdout);

            if (line_buffer[bytes_read - 1] != '\n')
            {
                printf_P(PSTR(" <no new-line>\n"));
            }
            else
            {
                --bytes_read;
            }

            w5500_receive_from_send_to_data.socket = 1;
            w5500_receive_from_send_to_data.ip_address = uint32_from_8(1, 2, 168, 192);
            w5500_receive_from_send_to_data.port = htons_temp(49000);
            w5500_receive_from_send_to_data.count = bytes_read;
            w5500_receive_from_send_to_data.buffer = (uint8_t*) line_buffer;

            device_ioctl(w5500_device, W5500_DEVICE_IOCTL_SOCKET_SEND_TO, &w5500_receive_from_send_to_data);
        }

        mutex_unlock(&io_mutex);
    }
}
