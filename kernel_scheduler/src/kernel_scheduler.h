#ifndef KERNEL_SCHEDULER_H
#define KERNEL_SCHEDULER_H

#include <stdio.h>
#include <stdlib.h>
#include <commons/log.h>
#include <commons/config.h>
#include <commons/collections/queue.h>
#include <pthread.h>

#include "conexion.h"
#include "protocolo.h"

// module_type permitidos[] = {
//     MODULE_CPU,
//     MODULE_IO
// };

typedef enum {
    NEW,
    READY,
    EXEC,
    BLOCK,
    SUSP_READY,
    SUSP_BLOCK,
    EXIT
} estadoProceso;

typedef struct {
    int pid;
    int pc;
    estadoProceso estado;
    char* path;
} t_pcb;


int generar_pid(void);
t_pcb* crear_pcb(char* path);

void* atender_cpu(void* arg);
void* atender_io(void* arg);//hacerlos!

void planificador_largo_plazo(void);
void planificador_corto_plazo(void);
void planificar_FIFO(); 
void planificar_RR();
void planificar_CMN();


#endif