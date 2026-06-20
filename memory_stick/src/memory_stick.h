
#ifndef MEMORY_STICK_H
#define MEMORY_STICK_H

#include <stdio.h>
#include <stdlib.h>

#include <commons/log.h>
#include <commons/config.h>
#include <pthread.h>
#include "conexion.h"
#include "protocolo.h"

typedef struct {
    int id;
    int base_fisica;
    int tamanio;
    int memory_delay;
    void* memoria;
    t_log* logger;
    pthread_mutex_t mutex_memoria;
} t_memory_stick_datos; //Info necesario para la ejecucion

typedef struct {
    int socket_cliente;
    int modulo_cliente;
    t_memory_stick_datos* datos_stick;
} t_ms_cliente_args;

//void enviar_tamanio_a_kernel_memory(int socket_km, int tamanio);
void recibir_datos_registro(int socket_km, t_memory_stick_datos* runtime);

void* atender_kernel_memory(void* args);
void* atender_cliente(void* args);

int atender_write_memory_stick(int socket, t_memory_stick_datos* runtime);
int atender_read_memory_stick(int socket, t_memory_stick_datos* runtime);

//Para validar que la lectura o escritura que te piden entre dentro del tamaño real del Memory Stick:
bool rango_valido(t_memory_stick_datos* runtime, int dir_fisica, int size);

int calcular_offset_local(t_memory_stick_datos* runtime, int dir_fisica);


#endif