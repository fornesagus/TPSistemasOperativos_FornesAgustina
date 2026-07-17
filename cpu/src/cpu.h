#ifndef CPU_H
#define CPU_H

#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <string.h>
#include <pthread.h>

// commons
#include <commons/log.h>
#include <commons/config.h>
#include <commons/collections/list.h>

#include <semaphore.h>
#include <math.h>
#include "conexion.h"
#include "protocolo.h"
#include "funciones_cpu.h"
#include "conexiones_a_modulos.h"

extern t_config* config;
extern t_log* logger;
extern int id_cpu;
extern t_exec_context* g_contexto_ejecucion;// Contexto de ejecución global para el proceso actual.
extern uint32_t g_pid_actual; 
extern uint32_t best_pid; 
extern t_instruccion* g_instruccion_actual;
extern int g_interrupcion_flag;
extern int socket_conexion_kernel_memory;
extern int socket_conexion_kernel_scheduler;
extern t_motivo_interrupcion motivo_de_interrupcion;
extern bool hubo_syscall;
//extern pthread_mutex_t mutex_aceptar_dispatch;

extern sem_t sem_aceptar_dispatch;
extern sem_t sem_respuesta_segmento;
extern sem_t sem_kernel_memory_conectada;
extern int base;
extern int limite;

extern t_list* lista_sticks;

#endif