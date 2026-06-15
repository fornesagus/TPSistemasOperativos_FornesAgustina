
#ifndef MEMORY_STICK_H
#define MEMORY_STICK_H

#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <string.h>
#include <commons/log.h>
#include <commons/config.h>
#include <conexion.h>
#include <protocolo.h>
#include <pthread.h>

extern void* memoria;
extern int tamanio_memoria;
extern int memory_delay;
extern t_log* logger;
extern pthread_mutex_t mutex_memoria; // lo uso porque varias cpus pueden escribir y leer al mismo tiempo


void* atender_cliente(void* arg);
void atender_read(int socket_cliente);
void atender_write(int socket_cliente);

#endif