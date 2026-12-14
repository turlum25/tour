/* SPDX-License-Identifier: MIT */
#ifndef TOUR_SOCKET_WORKER_H
#define TOUR_SOCKET_WORKER_H
#include "lwip/sys.h"
void tour_lwip_worker_step(void);
int tour_lwip_in_worker(void);
int tour_lwip_mutex_owned(sys_mutex_t *m);
int tour_socket_selftest(void);
#endif
