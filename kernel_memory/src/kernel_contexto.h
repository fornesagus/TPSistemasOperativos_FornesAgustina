
#ifndef KERNEL_CONTEXTO_H
#define KERNEL_CONTEXTO_H

#include "kernel_memory.h"


t_exec_context* obtener_contexto_ejecucion(int pid, t_log* logger);

void actualizar_contexto_ejecucion(
    int pid;
    t_exec_context* registros;
    t_log* logger;
);

void enviar_contexto_a_cpu(
    int socket;
    t_log* logger;
    t_exec_context* registros;
);

#endif