#ifndef PROTOCOLO_H
#define PROTOCOLO_H

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include "commons/collections/list.h"
#include "commons/log.h"
#include "commons/string.h"
#include <sys/socket.h>

typedef enum {
    MODULE_KERNEL_MEMORY,
    MODULE_KERNEL_SCHEDULER,
    MODULE_CPU,
    MODULE_IO,
    MODULE_SWAP,
    MODULE_MEMORY_STICK
} module_type;

typedef enum
{
    MENSAJE,
    PAQUETE
} op_code;

typedef struct
{
    int size;
    void* stream;
} t_buffer;


typedef struct
{
    op_code codigo_operacion;
    t_buffer* buffer;
} t_paquete;


// ---------- funciones básicas ----------


int recibir_operacion(int socket_cliente);


t_buffer* crear_buffer_pro();

t_paquete* crear_paquete_pro(op_code cod_op, t_buffer* buffer);

void* serializar_paquete_pro(t_paquete* paquete);


void enviar_paquete_pro(t_paquete* paquete, int conexion);


void destruir_buffer_pro(t_buffer* buffer);


void destruir_paquete_pro(t_paquete* paquete);

#endif