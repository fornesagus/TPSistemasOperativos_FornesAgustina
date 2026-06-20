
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




#endif