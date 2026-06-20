
#ifndef KERNEL_MEMORIAS_H
#define KERNEL_MEMORIAS_H

#include "kernel_memory.h"
#include "protocolo.h"

extern int base_fisica_global;
extern int siguiente_id_stick_memory;


void agregar_memoria_a_lista(
    t_list* valores_paquete,
    t_log* logger,
    int socket_cliente
);

typedef struct {
    int id;
    int socket_conexion; //socket de conexión con el memory stick.
    int size_memoria; //cantidad de memoria total que tiene la memoria.
    int base_global; //direccion global de la memoria, es donde comienza el stick.
    
} t_memory_stick;


#endif