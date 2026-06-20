#ifndef KS_TYPES_H
#define KS_TYPES_H

#include <stdbool.h>
#include <time.h>
#include <pthread.h>
#include <commons/collections/list.h>
#include <commons/collections/queue.h>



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

typedef struct t_queue_io {
    t_queue* queue;
    tipo_io_KS tipo_io;
    pthread_mutex_t mutex;
} t_queue_io;

typedef struct t_mutex_kernel {
    char* nombre;
    int pid_proceso_actual;
    t_queue* cola_bloqueados;
} t_mutex_kernel;

typedef struct t_list_ready {
    t_list* lista;
    t_algoritmo_planificacion algoritmo;
    pthread_mutex_t mutex;
} t_list_ready;


typedef struct t_cpu {
    int id_cpu;
    int socket_dispatch;
    int socket_interrupt;
    bool libre;
    t_pcb* pcb_ejecutando;
    int dispatch_id;
} t_cpu;

typedef struct t_io_kernel {
    tipo_io_KS tipo;
    int socket;
    bool libre;
    t_pcb* pcb_bloqueado;
} t_io_kernel;

#endif // KS_TYPES_H
