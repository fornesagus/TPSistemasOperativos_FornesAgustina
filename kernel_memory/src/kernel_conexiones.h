#ifndef KERNEL_CONEXIONES_H
#define KERNEL_CONEXIONES_H

#include <pthread.h>
#include <unistd.h>
#include <stdio.h>
#include <stdlib.h>
#include <commons/log.h>
#include <commons/config.h>
#include "tipos_km.h"
#include "conexion.h"
#include "protocolo.h"
#include "kernel_memory.h"
#include "utils_km.h"


extern int modulos_permitidos[];
extern int socket_conexion_scheduler;
extern int siguiente_id_stick_memory;

int atender_cliente(int socket_cliente, t_log* logger);
void* atender_kernel_scheduler(void* args);
void* atender_memory_stick(void* args);
void* atender_swap(void* args);
void* atender_cpu(void* args);


typedef struct {
    int id_cpu;
    int socket_cliente;
} t_cpu_conectada;

extern t_list* lista_cpus_conectadas;
extern pthread_mutex_t mutex_cpus_conectadas;
extern pthread_mutex_t mutex_physical_memory;

void registrar_cpu_conectada(int id_cpu, int socket_cliente);
void desregistrar_cpu_conectada(int socket_cliente);
void enviar_stick_a_cpu(int socket_cpu, t_memory_stick* stick, t_log* logger);
void enviar_lista_sticks_a_cpu(int socket_cpu, t_log* logger);
void notificar_nuevo_stick_a_cpus_conectadas(t_memory_stick* stick, t_log* logger);


t_rta_creacion_segmento manejar_compactacion(
    int socket_scheduler,
    int id_proceso,
    int id_segmento,
    int size_segmento,
    t_log* logger
);

bool solicitar_desalojo_para_compactacion(
    int socket_scheduler,
    int id_proceso,
    t_log* logger
);

bool ejecutar_compactacion(t_log* logger);

void notificar_fin_compactacion(
    int socket_scheduler,
    t_log* logger
);

void log_resultado_creacion_segmento(
    t_rta_creacion_segmento resultado,
    int id_proceso,
    int id_segmento,
    int size_segmento,
    t_log* logger
);

void responder_creacion_segmento(
    int socket_scheduler,
    t_rta_creacion_segmento resultado
);

#endif