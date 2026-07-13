#ifndef CONEXIONES_A_MODULOS_H
#define CONEXIONES_A_MODULOS_H
#include "cpu.h"
#include "estructuras_cpu.h"


extern int socket_conexion_kernel_memory;
extern int id_cpu;
extern uint32_t g_pid_actual;
extern uint32_t best_pid;
extern void* valor_leido;
extern int* base;
extern int* limite;
extern int socket_conexion_kernel_scheduler;
extern t_motivo_interrupcion motivo_de_interrupcion;
extern t_instruccion* g_instruccion_actual;
extern sem_t sem;
extern sem_t sem2;

//Conexiones 
void* conexion_kernel_memory (void* args);
// void* conexion_memory_stick (void* args);
void* conexion_kernel_scheduler (void* args);

int enviar_contexto_a_kernel_memory(void);
void devolver_motivo_interrupcion_a_ks();
int conectar_servidor_stick(info_server* stick_actual);

#endif