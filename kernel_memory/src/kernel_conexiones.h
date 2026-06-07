#ifndef KERNEL_CONEXIONES_H
#define KERNEL_CONEXIONES_H

#include <pthread.h>
#include <unistd.h>
#include <stdio.h>
#include <stdlib.h>
#include <commons/log.h>
#include <commons/config.h>

#include "conexion.h"
#include "protocolo.h"
#include "kernel_memory.h"
#include "utils_km.h"
#include "tipos_km.h"

extern int modulos_permitidos[];
extern int g_socket_conexion_scheduler;
extern int g_siguiente_id_stick_memory;

int atender_cliente(int socket_cliente, t_log* logger);
void* atender_kernel_scheduler(void* args);
void* atender_memory_stick(void* args);
void* atender_swap(void* args);
void* atender_cpu(void* args);

#endif