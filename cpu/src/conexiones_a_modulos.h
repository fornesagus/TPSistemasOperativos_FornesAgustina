#ifndef CONEXIONES_A_MODULOS_H
#define CONEXIONES_A_MODULOS_H
#include "cpu.h"
#include "estructuras_cpu.h"
#include "ciclo_de_instruccion.h"

extern int tam_max_segment;

//Conexiones 
void* conexion_kernel_memory (void* args);
// void* conexion_memory_stick (void* args);
void* conexion_kernel_scheduler (void* args);

int enviar_contexto_a_kernel_memory(void);
void devolver_motivo_interrupcion_a_ks();
int conectar_a_stick(t_memory_stick* stick_actual);
int conectar_a_stick_con_reintentos(t_memory_stick* stick_actual);

#endif