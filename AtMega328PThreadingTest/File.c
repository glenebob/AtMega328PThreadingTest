#include <stdint.h>
#include <stdlib.h>
#include <stdio.h>
#include <stdbool.h>
#include <string.h>

#include "F_CPU.h"

#include <avr/interrupt.h>
#include <avr/io.h>

#include "Math.h"
#include "Thread.h"
#include "Io.h"

#include "File.h"

#define FILE_SEEK 0b00000001
#define FILE_BUFFER_MALLOCD 0b00000010
#define FILE_BUFFER_READ 0b00001000
#define FILE_BUFFER_WRITE 0b00010000

typedef struct
{
    device_t *device;
    uint8_t buffer_fill;
    uint8_t buffer_offset;
    uint8_t flags;
} file_info_rw_t;

typedef struct
{
    file_info_rw_t file_info_rw;
    uint16_t size;
    uint16_t position;
} file_info_seek_t;

typedef struct {
    char	*buf;		/* buffer pointer */
    unsigned char unget;	/* ungetc() buffer */
    uint8_t	flags;		/* flags, see below */
    uint16_t	size;		/* size of buffer */
    int	len;		/* characters read or written so far */
    int	(*put)(char, struct __file *);	/* function to write one char to device */
    int	(*get)(struct __file *);	/* function to read one char from device */
    file_info_seek_t file_info;
} file_t;

static int file_getchar(FILE *stream);
static int file_putchar(char c, FILE *stream);
static int fflusht_internal(FILE *file, const void *buffer, uint8_t count, uint16_t timeout);

file_t stdin_file;
file_t stdout_err_file;

static uint16_t default_read_timeout;

FILE *create_file(device_t *device)
{
    if (!device)
    {
        return NULL;
    }

    thread_lock();

    if (!device_open(device, NULL))
    {
        thread_unlock();

        return NULL;
    }

    uint8_t device_flags;
    uint16_t device_size;
    uint8_t file_flags = __SMALLOC;
    int (*file_putc)(char, FILE *) = NULL;
    int (*file_getc)(FILE *) = NULL;

    device->function_table->info(device, &device_flags, &device_size);

    if (device_flags & DEVICE_READ)
    {
        file_flags |= _FDEV_SETUP_READ;
        file_getc = file_getchar;
    }

    if (device_flags & DEVICE_WRITE)
    {
        file_flags |= _FDEV_SETUP_WRITE;
        file_putc = file_putchar;
    }

    FILE *file;
    uint8_t file_info_size =
        device_flags & DEVICE_SEEK ?
        sizeof(file_info_seek_t) :
        sizeof(file_info_rw_t);
    uint8_t file_size = sizeof(FILE) - sizeof(void*) + file_info_size;

    file = malloc(file_size);

    if (!file)
    {
        device_close(device);

        thread_unlock();

        return NULL;
    }

    memset(file, 0, file_size);

    file->buf = NULL;
    file->size = 0;
    file->len = 0;

    fdev_setup_stream(file, file_putc, file_getc, file_flags);

    file_info_seek_t *file_info = (file_info_seek_t*) &file->udata;

    file_info->file_info_rw.device = device;

    if (device_flags & DEVICE_SEEK)
    {
        file_info->file_info_rw.flags = FILE_SEEK;
        file_info->size = device_size;
        file_info->position = 0;
    }
    else
    {
        file_info->file_info_rw.flags = 0;
    }

    thread_unlock();

    return file;
}

int fclose(FILE *file)
{
    if (!file)
    {
        return -1;
    }

    file_info_seek_t *file_info = (file_info_seek_t*) &file->udata;

    thread_lock();

    device_close(file_info->file_info_rw.device);

    if (file_info->file_info_rw.flags & FILE_BUFFER_MALLOCD)
    {
        free(file->buf);
    }

    if (file->flags & __SMALLOC)
    {
        free(file);
    }

    thread_unlock();

    return 0;
}

void stdio_initialize(device_t *device)
{
    if (!device_open(device, NULL))
    {
        return;
    }

    fdev_setup_stream((FILE*) &stdin_file, NULL, file_getchar, _FDEV_SETUP_READ);

    stdin_file.size = 0;
    stdin_file.file_info.file_info_rw.device = device;

    fdev_setup_stream((FILE*) &stdout_err_file, file_putchar, NULL, _FDEV_SETUP_WRITE);

    stdout_err_file.size = 0;
    stdout_err_file.file_info.file_info_rw.device = device;

    stdin = (FILE*) &stdin_file;
    stdout = (FILE*) &stdout_err_file;
    stderr = (FILE*) &stdout_err_file;

    setvbuf((FILE*) &stdin_file, NULL, 0, 10);
    setvbuf((FILE*) &stdout_err_file, NULL, _IOLBF, 10);
};

void stdio_crash_initialize(device_t *device)
{
    if (stdin)
    {
        fclose(stdin);
        stdin = NULL;
    }

    if (stdout)
    {
        stdout = NULL;
    }

    if (!stderr)
    {
        if (!device_open(device, NULL))
        {
            return;
        }

        stderr = (FILE*) &stdout_err_file;
    }

    fdev_setup_stream((FILE*) &stdout_err_file, file_putchar, NULL, _FDEV_SETUP_WRITE);

    stdout_err_file.size = 0;
    stdout_err_file.file_info.file_info_rw.device = device;
}

void stdin_set_getchar_timeout(uint16_t timeout)
{
    default_read_timeout = timeout;
}

static int read_write_result_to_get_put_result(size_t result, char c)
{
    if (result == -1)
    {
        return _FDEV_ERR;
    }
    else if (result == 0)
    {
        return _FDEV_EOF;
    }
    else
    {
        return c;
    }
}

static int file_getchar(FILE *file)
{
    char c;
    size_t result = freadt(&c, sizeof(char), 1, file, default_read_timeout);

    return read_write_result_to_get_put_result(result, c);
}

static int file_putchar(char c, FILE *file)
{
    size_t result = fwritet(&c, sizeof(char), 1, file, 0);

    return read_write_result_to_get_put_result(result, 0);
}

size_t fread(void *buffer, size_t size, size_t nmemb, FILE *file)
{
    return freadt(buffer, size, nmemb, file, default_read_timeout);
}

size_t freadt(void *buffer, size_t size, size_t nmemb, FILE *file, uint16_t timeout)
{
    if (!file)
    {
        return -1;
    }

    if (!(file->flags & __SRD))
    {
        return -1;
    }

    file_info_seek_t *file_info = (file_info_seek_t*) &file->udata;
    uint8_t count = (uint8_t) min_size(size * nmemb, 0xFF);
    size_t result;

    if (file->buf)
    {
        if (file_info->file_info_rw.flags & FILE_BUFFER_WRITE)
        {
            return -1;
        }

        if (file_info->file_info_rw.buffer_fill)
        {
            result = min_size(count, file_info->file_info_rw.buffer_fill - file_info->file_info_rw.buffer_offset);

            memcpy(buffer, file->buf + file_info->file_info_rw.buffer_offset, result);

            file_info->file_info_rw.buffer_offset += result;

            if (file_info->file_info_rw.buffer_offset == file_info->file_info_rw.buffer_fill)
            {
                file_info->file_info_rw.flags &= ~FILE_BUFFER_READ;
                file_info->file_info_rw.buffer_fill = 0;
                file_info->file_info_rw.buffer_offset = 0;
            }
        }
        else
        {
            if (count > file->size)
            {
                result = file_info->file_info_rw.device->function_table->read(file_info->file_info_rw.device, file_info->position, (uint8_t*) buffer, count, timeout);
            }
            else
            {
                result = file_info->file_info_rw.device->function_table->read(file_info->file_info_rw.device, file_info->position, (uint8_t*) file->buf, file->size, timeout);
            }

            if (result == -1)
            {
                return -1;
            }

            if (!result)
            {
                return 0;
            }

            if (file_info->file_info_rw.flags & FILE_SEEK)
            {
                file_info->position += result;
            }

            if (count <= file->size)
            {
                file_info->file_info_rw.flags |= FILE_BUFFER_READ;

                file_info->file_info_rw.buffer_fill += result;

                result = min_size(count, file_info->file_info_rw.buffer_fill - file_info->file_info_rw.buffer_offset);

                memcpy(buffer, file->buf + file_info->file_info_rw.buffer_offset, result);

                file_info->file_info_rw.buffer_offset += result;

                if (file_info->file_info_rw.buffer_offset == file_info->file_info_rw.buffer_fill)
                {
                    file_info->file_info_rw.flags &= ~FILE_BUFFER_READ;
                    file_info->file_info_rw.buffer_fill = 0;
                    file_info->file_info_rw.buffer_offset = 0;
                }
            }
        }
    }
    else
    {
        result = file_info->file_info_rw.device->function_table->read(file_info->file_info_rw.device, file_info->position, buffer, (uint8_t) count, timeout);

        if (result == -1)
        {
            return -1;
        }

        if (!result)
        {
            return 0;
        }

        if (file_info->file_info_rw.flags & FILE_SEEK)
        {
            file_info->position += result;
        }
    }

    return result / size;
}

size_t fwrite(const void *buffer, size_t size, size_t nmemb, FILE *file)
{
    return fwritet(buffer, size, nmemb, file, 0);
}

size_t fwritet(const void *buffer_void, size_t size, size_t nmemb, FILE *file, uint16_t timeout)
{
    if (!file)
    {
        return -1;
    }

    if (!(file->flags & __SWR))
    {
        return -1;
    }

    uint8_t *buffer = (uint8_t*) buffer_void;
    file_info_seek_t *file_info = (file_info_seek_t*) &file->udata;
    uint16_t count = size * nmemb;

    if (file_info->file_info_rw.flags & FILE_BUFFER_READ)
    {
        return -1;
    }

    while (count)
    {
        if (!file->buf || (!file_info->file_info_rw.buffer_fill && (count >= file->size)))
        {
            if (file_info->file_info_rw.flags & _IOLBF)
            {
                uint8_t line_length = 0;

                while (count)
                {
                    uint8_t b = buffer[line_length];
                    --count;
                    ++line_length;

                    if (b == 0x0A || line_length == 0xFF)
                    {
                        int result = fflusht_internal(file, buffer, line_length, timeout);

                        if (result == -1)
                        {
                            return -1;
                        }

                        buffer += line_length; // + 1;
                        line_length = 0;

                        break;
                    }
                }
            }
            else
            {
                uint8_t device_count = min_size(count, 0xFF);

                int result = fflusht_internal(file, buffer, device_count, timeout);

                if (result == -1)
                {
                    return -1;
                }

                buffer += device_count;
                count -= device_count;
            }
        }
        else
        {
            file_info->file_info_rw.flags |= FILE_BUFFER_WRITE;

            if (file_info->file_info_rw.flags & _IOLBF)
            {
                while (count && (file_info->file_info_rw.buffer_fill < file->size))
                {
                    uint8_t b = buffer[0];

                    *((uint8_t*) (file->buf + file_info->file_info_rw.buffer_fill)) = b;

                    ++buffer;
                    --count;
                    ++file_info->file_info_rw.buffer_fill;

                    if (b == 0x0A || file_info->file_info_rw.buffer_fill == file->size)
                    {
                        int result = fflusht_internal(file, file->buf, file_info->file_info_rw.buffer_fill, timeout);

                        if (result == -1)
                        {
                            return -1;
                        }

                        file_info->file_info_rw.buffer_fill = 0;
                        file_info->file_info_rw.flags &= ~FILE_BUFFER_WRITE;

                        break;
                    }
                }
            }
            else
            {
                uint8_t copy_count = min_size(count, file->size - file_info->file_info_rw.buffer_fill);

                memcpy(file->buf + file_info->file_info_rw.buffer_fill, buffer, copy_count);

                buffer += copy_count;
                count -= copy_count;
                file_info->file_info_rw.buffer_fill += copy_count;

                if (file_info->file_info_rw.buffer_fill == file->size)
                {
                    int result = fflusht_internal(file, file->buf, file_info->file_info_rw.buffer_fill, timeout);

                    if (result == -1)
                    {
                        return -1;
                    }

                    file_info->file_info_rw.buffer_fill = 0;
                    file_info->file_info_rw.flags &= ~FILE_BUFFER_WRITE;
                }
            }
        }
    }

    return nmemb;
}

int fseek(FILE *file, long offset, int whence)
{
    return fseekt(file, offset, whence, 0);
}

int fseekt(FILE *file, long offset, int whence, uint16_t timeout)
{
    if (!file)
    {
        return -1;
    }

    file_info_seek_t *file_info = (file_info_seek_t*) &file->udata;

    if (!(file_info->file_info_rw.flags & FILE_SEEK))
    {
        return -1;
    }

    switch (whence)
    {
        case SEEK_SET:
            if (offset < 0 || offset > file_info->size)
            {
                return -1;
            }

            break;

        case SEEK_CUR:
        {
            offset = file_info->position + offset;

            if (offset < 0)
            {
                return -1;
            }
            else
            {
                if (offset > file_info->size)
                {
                    return -1;
                }
            }

            break;
        }

        case SEEK_END:
            if (offset > 0)
            {
                return -1;
            }

            offset = file_info->size + offset;

            if (offset < 0)
            {
                return -1;
            }

            break;

        default:
            return -1;
    }

    if (file_info->position != (uint16_t) offset)
    {
        if (file->buf && file_info->file_info_rw.buffer_fill)
        {
            if (file_info->file_info_rw.flags & FILE_BUFFER_WRITE)
            {
                if (fflusht(file, timeout) == -1)
                {
                    return -1;
                }
            }

            file_info->file_info_rw.flags &= ~(FILE_BUFFER_READ | FILE_BUFFER_WRITE);
            file_info->file_info_rw.buffer_fill = 0;
            file_info->file_info_rw.buffer_offset = 0;
        }
    }

    file_info->position = (uint16_t) offset;

    return 0;
}

int fflush(FILE *file)
{
    return fflusht(file, 0);
}

int fflusht(FILE *file, uint16_t timeout)
{
    if (!file)
    {
        return -1;
    }

    if (!(file->flags & __SWR))
    {
        return -1;
    }

    file_info_seek_t *file_info = (file_info_seek_t*) &file->udata;

    if (!file->buf || !file_info->file_info_rw.buffer_fill)
    {
        return 0;
    }

    if (file_info->file_info_rw.flags & FILE_BUFFER_READ)
    {
        file_info->file_info_rw.flags &= ~FILE_BUFFER_READ;
        file_info->file_info_rw.buffer_fill = 0;
        file_info->file_info_rw.buffer_offset = 0;

        return 0;
    }

    int result = fflusht_internal(file, file->buf, file_info->file_info_rw.buffer_fill, timeout);

    if (result == -1)
    {
        return result;
    }

    file_info->file_info_rw.flags &= ~FILE_BUFFER_WRITE;
    file_info->file_info_rw.buffer_fill = 0;

    return result;
}

static int fflusht_internal(FILE *file, const void *buffer, uint8_t count, uint16_t timeout)
{
    file_info_seek_t *file_info = (file_info_seek_t*) &file->udata;

    size_t result = file_info->file_info_rw.device->function_table->write(file_info->file_info_rw.device, file_info->position, buffer, count, timeout);

    if (result == -1)
    {
        return -1;
    }

    if (file_info->file_info_rw.flags & FILE_SEEK)
    {
        file_info->position += result;
    }

    return 0;
}

int setvbuf(FILE *file, char *buffer, int mode, size_t size)
{
    if (!file)
    {
        return -1;
    }

    if (!size)
    {
        return 0;
    }

    if (size > 0xFF)
    {
        return -1;
    }

    file_info_rw_t *file_info = (file_info_rw_t*) &file->udata;

    file_info->flags |= mode;
    file->size = size;
    file->len = 0;

    if (!buffer)
    {
        thread_lock();

        buffer = malloc(size);

        if (!buffer)
        {
            thread_unlock();

            return -1;
        }

        thread_unlock();

        file_info->flags |= FILE_BUFFER_MALLOCD;
    }

    file->buf = buffer;
    file_info->buffer_fill = 0;
    file_info->buffer_offset = 0;

    return 0;
}
