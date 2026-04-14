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



#endif