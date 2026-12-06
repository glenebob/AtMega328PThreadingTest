#pragma once

#include <stdio.h>

#include "Io.h"

#define _IOLBF 0b00000100

#define fflush(f) file_fflush(f)

void stdio_initialize(device_t *device);
void stdio_crash_initialize(device_t *device);
void stdin_set_getchar_timeout(uint16_t timeout);
FILE *create_file(device_t *device);
size_t freadt(void *buffer, size_t size, size_t nmemb, FILE *file, uint16_t timeout);
size_t fwritet(const void *buffer, size_t size, size_t nmemb, FILE *file, uint16_t timeout);
int fseekt(FILE *file, long offset, int whence, uint16_t timeout);
int file_fflush(FILE *file);
int fflusht(FILE *file, uint16_t timeout);
int setvbuf(FILE *file, char *buf, int mode, size_t size);