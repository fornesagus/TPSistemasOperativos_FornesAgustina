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


int generar_pid(void);
t_pcb* crear_pcb(char* path, int prioridaz);//habria que pasarle la prioridad tambien? AVERIGUAR!
t_cpu* obtener_cpu_libre();
char* estado_a_string(estadoProceso estado);


void* atender_cpu(void* arg);
void* atender_io(void* arg);//hacerlos!

void* planificador_largo_plazo(void* arg);
void* planificador_corto_plazo(void* arg);
void* reloj_quantum(void* arg);

void cambiar_estado(t_pcb* pcb, estadoProceso nuevo_estado);
void interrumpir_cpu_por_quantum(t_cpu* cpu, int pid);
void enviar_dispatch_a_cpu(t_cpu* cpu, t_pcb* pcb);
void liberar_cpu(t_cpu* cpu);

void manejar_exit(t_cpu* cpu);
void manejar_quantum_completo(t_cpu* cpu);
void manejar_io_desde_cpu(t_cpu* cpu);
void manejar_init_proc(t_cpu* cpu);

#endif