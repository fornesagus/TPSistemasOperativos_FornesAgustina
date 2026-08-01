#ifndef KERNEL_MEMORY_H
#define KERNEL_MEMORY_H
#include <pthread.h>
#include <unistd.h>

#include <stdio.h>
#include <stdlib.h>
#include <stdbool.h>
#include <semaphore.h>

#include <commons/log.h>
#include <commons/config.h>
#include "tipos_km.h"
#include "conexion.h"
#include "protocolo.h"

extern e_algoritmo_asignacion algoritmo_asignacion;
extern int segment_max_size;
extern t_swap* swap; 
extern t_list* tabla_segmentos_swap;
extern bool* bloques_swap_ocupados;
extern int cantidad_bloques_swap;
extern t_physical_memory* physical_memory; //representa la memoria física total del sistema, incluyendo los memory sticks conectados, con su cantidad total de memoria y la lista de memorias conectadas.
extern char* scripts_basepath;
extern t_dictionary* diccionario_procesos; // Diccionario para almacenar los "PCB" de los procesos en memoria, con el PID como clave.
extern t_dictionary* diccionario_programas; // Diccionario para almacenar las instrucciones de cada proceso, con el PID como clave.
extern int instruction_delay;
extern int compaction_delay;
extern t_list* lista_memorias;

extern sem_t sem_operacion_stick;
extern bool estado_operacion_stick;

extern void* datos_operacion_stick;
extern int tamanio_datos_operacion_stick;

extern pthread_mutex_t mutex_operacion_stick;
extern pthread_mutex_t mutex_solicitud_stick;
//estructura para mandar argumentos al hilo de atención a clientes, que incluye el socket del cliente y el logger.
typedef struct {
    int socket_cliente;
    t_log* logger;
} t_cliente_args;



#endif