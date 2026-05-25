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




typedef enum
{
    INSTRUCCION_NOOP,
    INSTRUCCION_SET,
    INSTRUCCION_MOV_IN,
    INSTRUCCION_MOV_OUT,
    INSTRUCCION_SUM,
    INSTRUCCION_SUB,
    INSTRUCCION_JNZ,
    INSTRUCCION_COPY_MEM,
    INSTRUCCION_MUTEX_CREATE,
    INSTRUCCION_MUTEX_LOCK,
    INSTRUCCION_MUTEX_UNLOCK,
    INSTRUCCION_MEM_ALLOC,
    INSTRUCCION_MEM_FREE,
    INSTRUCCION_SLEEP,
    INSTRUCCION_STDOUT,
    INSTRUCCION_STDIN,
    INSTRUCCION_INIT_PROC,
    INSTRUCCION_EXIT
} instruccionCPU_code;


typedef union {
    uint32_t entero;
    char* str;
} t_operando;

//==============================================
// typedef struct {
//     char* nombre;
//     t_list* tokens;
//     instruccionCPU_code opcode;
//     t_operando operandos[2];
//     t_exec_fn funcion;


// } t_instruccion;
// typedef void (*t_exec_fn)(t_instruccion*);
typedef struct t_instruccion t_instruccion;

typedef void (*t_exec_fn)(t_instruccion*);

struct t_instruccion {
    char* nombre;
    t_list* tokens;
    instruccionCPU_code opcode;
    t_operando operandos[2];
    t_exec_fn funcion;
};
//================================================





void* conexion_kernel_memory(void* args);
void* conexion_memory_stick(void* args);
void* conexion_kernel_scheduler(void* args);

int enviar_contexto_a_kernel_memory(void);
void actualizar_contexto_ejecucion(t_exec_context* contexto_recibido);

void* ejecutar_ciclo_intruccion(void* args);
void fetch(void);
void decode(void);
void execute(void);
void check_interrupt(void);



#endif