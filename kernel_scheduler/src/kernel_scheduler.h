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
#include "syscalls.h"
#include "ks_types.h"

// Prototipos generales
void inicializar_estructuras(void);
void finalizar_kernel(void);

// Tipos compartidos en ks_types.h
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