#ifndef KERNEL_SCHEDULER_H
#define KERNEL_SCHEDULER_H

#include <stdio.h>
#include <stdbool.h>
#include <stdlib.h>
#include <pthread.h>
#include <semaphore.h>

#include <commons/log.h>
#include <commons/config.h>
#include <commons/collections/queue.h>
#include <commons/collections/list.h>
#include <commons/collections/dictionary.h>

#include "conexion.h"
#include "protocolo.h"
#include "conexiones_modulos.h"
#include "planificacion.h"
#include "syscall_io.h"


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
    int prioridad;
    estadoProceso estado;
    char* path;
} t_pcb;

typedef struct {
    int id_cpu;
    int socket_dispatch;
    int socket_interrupt;
    bool libre;
    t_pcb* pcb_ejecutando;
} t_cpu;
//modificar los nombres de los structs
typedef enum {
    IO_STDIN,
    IO_STDOUT,
    IO_SLEEP
} tipo_io_KS; 

typedef struct {
    tipo_io_KS tipo;
    int socket;
    bool libre;
    t_pcb* pcb_bloqueado;
} t_io_kernel;

typedef struct {
    char* nombre;
    int pid_proceso_actual;
    t_queue* cola_bloqueados;
} t_mutex_kernel;




#endif