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


#include "conexion.h"
#include "protocolo.h"


typedef struct 
{
    uint32_t PC;
    uint8_t AX;
    uint8_t BX;
    uint8_t CX;
    uint8_t DX;
    uint32_t EAX;
    uint32_t EBX;
    uint32_t ECX;
    uint32_t EDX;
    uint32_t SI;
    uint32_t DI;
} t_exec_context;

void* conexion_kernel_memory(void* args);
void* conexion_memory_stick(void* args);
void* conexion_kernel_scheduler(void* args);

int enviar_contexto_a_kernel_memory(void);
void actualizar_contexto_ejecucion(t_list* valores);

void* ejecutar_ciclo_intruccion(void* args);
void fetch(void);
void decode(void);
void execute(void);
void check_interrupt(void);





#endif