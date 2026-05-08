#ifndef KERNEL_MEMORY_H
#define KERNEL_MEMORY_H
#include <pthread.h>
#include <unistd.h>

#include <stdio.h>
#include <stdlib.h>
#include <commons/log.h>
#include <commons/config.h>

#include "conexion.h"
#include "protocolo.h"

//estructura para mandar argumentos al hilo de atención a clientes, que incluye el socket del cliente y el logger.
typedef struct {
    int socket_cliente;
    t_log* logger;
} t_cliente_args;

typedef struct {
    int base;
    int size;
    int id_memoria; // id de la memoria a la que pertenece el segmento
}t_segmento;

typedef struct {
    uint32_t PC;
    uint8_t AX;
    uint8_t BX;
    uint8_t CX;
    uint8_t DX;
    uint32_t EAX;
    uint32_t EBX;
    uint32_t ECX;
    uint32_t EDX;
    uint32_t SI;
    uint32_t DI;
} t_registros_cpu;

typedef struct {
    //int PID; se supone que esta el la clave del diccionario, no hace falta que esté acá también, pero si se quiere poner no hay problema.
    char* path_intrucciones;
    t_registros_cpu registros;
    t_list* segmentos; // Lista de t_segmentos, cada uno con base y size.
}t_pcb_memoria;


typedef struct {
    t_list* instrucciones; // Lista de instrucciones (char*)
    int cantidad;
} t_programa;

typedef struct {
    int id;
    int cantidad_memoria;
    int socket_conexion; //socket de conexión con el memory stick.
} t_memory_stick;

#endif