#ifndef KERNEL_MEMORY_H
#define KERNEL_MEMORY_H
#include <pthread.h>
#include <unistd.h>

#include <stdio.h>
#include <stdlib.h>
#include <commons/log.h>
#include <commons/config.h>
#include "tipos_km.h"
#include "conexion.h"
#include "protocolo.h"

extern e_algoritmo_asignacion g_algoritmo_asignacion;
extern int g_segment_max_size;
extern t_swap* g_swap; 
extern t_physical_memory* g_physical_memory; //representa la memoria física total del sistema, incluyendo los memory sticks conectados, con su cantidad total de memoria y la lista de memorias conectadas.
extern char* g_scripts_basepath;
extern t_dictionary* g_diccionario_procesos; // Diccionario para almacenar los "PCB" de los procesos en memoria, con el PID como clave.
extern t_dictionary* g_diccionario_programas; // Diccionario para almacenar las instrucciones de cada proceso, con el PID como clave.
extern int g_instruction_delay;
extern int g_compaction_delay;

//estructura para mandar argumentos al hilo de atención a clientes, que incluye el socket del cliente y el logger.
typedef struct {
    int socket_cliente;
    t_log* logger;
} t_cliente_args;



#endif