/* SPDX-License-Identifier: MIT */
#ifndef TOUR_FILE_OUTPUT_H
#define TOUR_FILE_OUTPUT_H
#include <stddef.h>
struct tour_file_output;
struct tour_file_output *tour_file_begin(const char *path);
int tour_file_write(struct tour_file_output *out, const void *data, size_t size);
int tour_file_finish(struct tour_file_output *out, int complete);
#endif
