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

int generar_pid(void);
t_pcb* crear_pcb(char* path, int prioridad);
t_cpu* obtener_cpu_libre();
char* estado_a_string(estadoProceso estado);
void avisar_creacion_proceso_a_memoria(t_pcb* pcb);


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

void manejar_sleep(t_cpu* cpu);
void manejar_stdin(t_cpu* cpu);
void manejar_stdout(t_cpu* cpu);

tipo_io_KS tipo_io_desde_string(char* tipo);
void bloqueado_io(t_cpu* cpu);
void finalizar_io(t_io_kernel* io);
t_io_kernel* io_libre(tipo_io_KS tipo);

void manejar_mutex_create(t_cpu* cpu);
void manejar_mutex_lock(t_cpu* cpu);
void manejar_mutex_unlock(t_cpu* cpu);
t_mutex_kernel* buscar_mutex(char* nombre);



#endif