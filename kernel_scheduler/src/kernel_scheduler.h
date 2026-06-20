#ifndef KERNEL_SCHEDULER_H_
#define KERNEL_SCHEDULER_H_

#include <stdio.h>
#include <stdlib.h>
#include <stdbool.h>
#include <pthread.h>
#include <semaphore.h>
#include <time.h>
#include <commons/log.h>
#include <commons/config.h>
#include <commons/collections/list.h>
#include <commons/collections/queue.h>
#include "protocolo.h"
#include "conexion.h"
#include "syscalls.h"

// Prototipos generales
void inicializar_estructuras(void);
void finalizar_kernel(void);

//Estructuras
typedef enum {
    REPLANIFICAR,
    BLOCK_PROCESS,
    UNBLOCK_PROCESS,
    INTERRUPTION_QUANTUM_CONFIRMED,
    PREEMTION,
    INTERRUPTION_COMPACTATION_CONFIRMED,
    COMPACTATION_FINISH

} code_st_scheduler;

typedef struct{
    code_st_scheduler code;
    void* arg;
}t_st_scheduler_request;

typedef enum {
    NEW,
    READY,
    EXEC,
    BLOCK,
    SUSP_READY,
    SUSP_BLOCK,
    EXIT
} estadoProceso;
//modificar los nombres de los structs
typedef enum {
    IO_STDIN,
    IO_STDOUT,
    IO_SLEEP
} tipo_io_KS; 

typedef enum {
    FIFO,
    RR,
    CMN
}t_algoritmo_planificacion;
typedef struct {
    t_queue* queue;//dentro tiene t_pedido_io
    tipo_io_KS tipo_io;
    pthread_mutex_t mutex;
}t_queue_io;
typedef struct t_pcb {
    int pid;
    int pc;
    int prioridad_original;
    int prioridad_actual;
    estadoProceso estado;
    char* path;//direccion relativa donde se encunetran sus intrucciones (util para KM)
    t_list* mutex_poseidos; //recursos tomados.(necesario para herencia de prioridades y manejar mutex)
    struct timespec blocked_since; //guarda el instante en que se bloqueo.
    struct timespec suspended_since; //guarda el instante en que se suspendio.
    struct t_cpu* cpu;//si esta en EXEC este es el CPU que lo ejecuta
    t_syscall* syscall;
} t_pcb; //revisar. talvez un mutex por cada pcb? ya que puede ocurrir condicion de carrera al leer/cambiar el estado, solucion usar el mutex en cambiar_estado() y agregar un leer_estado().

typedef struct t_cpu {
    int id_cpu;
    int socket_dispatch;
    int socket_interrupt;
    bool libre;
    t_pcb* pcb_ejecutando;
    int dispatch_id; // puede ser un timmer_id , pero la funcion es que en RR al hacer sleep verifique que corresponde.
} t_cpu;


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

typedef struct {
    t_list* lista;
    t_algoritmo_planificacion algoritmo;
    pthread_mutex_t mutex;
}t_list_ready;

// Variables globales compartidas
extern t_log* logger;

extern t_algoritmo_planificacion algoritmo_planificacion;
extern char** algoritmos_cmn;
extern int rr_quantum;
extern int suspension_timeout;
extern int conexion_memoria;

extern int contador_pid;
extern int contador_cpu;

extern t_dictionary* g_pcb_table;


extern t_queue_io* cola_pedidos_io_sleep;
extern t_queue_io* cola_pedidos_io_stdin;
extern t_queue_io* cola_pedidos_io_stdout;
extern t_list* lista_colas_ready;
extern t_list* cpus_conectadas;
extern t_list* ios_conectadas;
extern t_list* lista_mutex;
extern t_list* lista_procesos_susp;

extern t_queue* cola_pedidos_st_scheduler;
extern t_queue* cola_pedidos_syscalls;
extern t_queue* cola_new;
extern t_queue* cola_ready;
extern t_queue* cola_block;
extern t_queue* cola_exit;

extern pthread_mutex_t mutex_mutexes;
extern pthread_mutex_t mutex_new;
extern pthread_mutex_t mutex_ready;
extern pthread_mutex_t mutex_block;
extern pthread_mutex_t mutex_exec;
extern pthread_mutex_t mutex_CPUs;
extern pthread_mutex_t mutex_exit;
extern pthread_mutex_t mutex_IOs;
extern pthread_mutex_t mutex_procesos_susp;
extern pthread_mutex_t mutex_cola_pedidos_syscalls;//protege cola de syscalls
extern pthread_mutex_t mutex_cola_pedidos_st_scheduler;

extern pthread_cond_t cond_cola_block;
pthread_mutex_t mutex_compactacion_finalizada;

extern sem_t sem_procesos_new;
extern sem_t sem_procesos_ready;
extern sem_t sem_cpus_libres;

extern sem_t sem_io_libres_sleep;
extern sem_t sem_io_libres_stdin;
extern sem_t sem_io_libres_stdout;

extern sem_t sem_pedidos_io_sleep;
extern sem_t sem_pedidos_io_stdin;
extern sem_t sem_pedidos_io_stdout;

extern sem_t sem_pedidos_syscalls;


#endif