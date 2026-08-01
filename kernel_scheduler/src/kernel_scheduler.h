#ifndef KERNEL_SCHEDULER_H_
#define KERNEL_SCHEDULER_H_
#include "protocolo.h"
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

// Prototipos generales
void inicializar_estructuras(void);
void finalizar_kernel(void);

typedef enum {
    NEW,
    READY,
    EXEC,
    BLOCK,
    SUSP_READY,
    SUSP_BLOCK,
    EXIT
} estadoProceso;

typedef struct t_pcb t_pcb;
typedef struct t_cpu t_cpu;
 struct t_pcb {
    int pid;
    int prioridad_original;
    int prioridad_actual;
    estadoProceso estado;
    char* path;
    t_list* mutex_poseidos;
    struct timespec blocked_since;
    struct timespec suspended_since;
    void* syscall; //posible elimincaion de este atributo/campo.
    t_cpu* cpu_preferida;
    bool desuspension_en_curso;
    pthread_mutex_t mutex; 
} ;

 struct t_cpu {
    int id_cpu;
    int socket_dispatch;
    int socket_interrupt;
    bool libre;
    t_pcb* pcb_ejecutando;
    int dispatch_id;

    bool bloqueada_por_compactacion; //cuando se interrumpe ejecución para compactar, una vez terminado si esta es true se re toma la ejecucion
    bool pedido_desalojo;

    bool esperando_respuesta_memoria;
} ;

typedef enum {
    IO_STDIN,
    IO_STDOUT,
    IO_SLEEP
} tipo_io_KS;

typedef enum {
    FIFO,
    RR,
    CMN
} t_algoritmo_planificacion;


typedef struct t_list_ready {
    t_list* lista;
    t_algoritmo_planificacion algoritmo;
    int prioridad;
    //pthread_mutex_t mutex;
} t_list_ready;




typedef struct t_io_kernel {
    tipo_io_KS tipo;
    int socket;
    bool libre;
    t_pcb* pcb_bloqueado;
} t_io_kernel;

typedef struct {
    t_cpu* cpu;
    int dispatch_id;
} t_quantum_args;

// Variables globales compartidas
extern t_log* logger;


extern t_algoritmo_planificacion algoritmo_planificacion;
extern char** algoritmos_cmn;
extern int rr_quantum;
extern int suspension_timeout;
extern int conexion_memoria;
extern bool queue_preemption;
extern int contador_pid;
extern int contador_cpu;

extern t_dictionary* pcb_table;
extern pthread_mutex_t mutex_pcb_table;
extern pthread_mutex_t mutex_transicion; 


extern t_queue* cola_pedidos_io_sleep;
extern pthread_mutex_t m_cola_pedidos_io_sleep;

extern t_queue* cola_pedidos_io_stdin;
extern pthread_mutex_t m_cola_pedidos_io_stdin;

extern t_queue* cola_pedidos_io_stdout;
extern pthread_mutex_t m_cola_pedidos_io_stdout;

extern t_list* lista_colas_ready;
extern pthread_mutex_t mutex_cola_ready;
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
extern pthread_mutex_t mutex_lista_cpu;
extern pthread_mutex_t mutex_exit;
extern pthread_mutex_t mutex_lista_io;
extern pthread_mutex_t mutex_procesos_susp;
extern pthread_mutex_t mutex_enviar_compact_ready;
extern pthread_mutex_t mutex_st_scheduler;

extern pthread_cond_t cond_cola_block;

extern sem_t sem_desalojo;

extern sem_t sem_procesos_new;
extern sem_t sem_procesos_ready;
extern sem_t sem_cpus_libres;
extern sem_t sem_cpus_desalojadas;

extern sem_t sem_io_libres_sleep;
extern sem_t sem_io_libres_stdin;
extern sem_t sem_io_libres_stdout;

extern sem_t sem_pedidos_io_sleep;
extern sem_t sem_pedidos_io_stdin;
extern sem_t sem_pedidos_io_stdout;

extern sem_t sem_pedidos_syscalls;
extern sem_t sem_pedidos_replanificar_st;



#endif