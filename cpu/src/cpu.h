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
#include <semaphore.h>

sem_t sem;
sem_init(&sem,0,0);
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
<<<<<<< HEAD

typedef struct
{
    int base;
    int limite;
}segment;

typedef struct
{
    void* registro;
    int tam;
}instruccion_mov_in;


=======
>>>>>>> main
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



<<<<<<< HEAD













//=======DESARROLLO DE FUNCIONES=================

int enviar_contexto_a_kernel_memory();
void actualizar_contexto_ejecucion(t_exec_context* contexto_recibido);
void* ejecutar_ciclo_intruccion(void* args);
void fetch ();
void decode ();
void execute();
void check_interrupt();
int instruccion_a_codigo(char* instruccion);
void fn_instruccion_NOOP(t_instruccion* instruccion);
void fn_instruccion_SET(t_instruccion* instruccion);
void fn_instruccion_SUM(t_instruccion* instruccion);
void fn_instruccion_SUB(t_instruccion* instruccion);
void fn_instruccion_JNZ(t_instruccion* instruccion);
void fn_instruccion_COPY_MEM(t_instruccion* instruccion);
void fn_instruccion_MOVE_IN(t_instruccion* instruccion);
void fn_instruccion_MOVE_OUT(t_instruccion* instruccion);
void fn_SYCALL(t_instruccion* instruccion);
t_list* separarEnTokens (char* palabra);
uint8_t* registro_16bits_involucrado(char*registro);
uint32_t* registro_32bits_involucrado(char*registro);
sycall_registro convertir_registro_a_enum(char* registro);
void actualizarPC();
void* recibir_interrupcion(void* args);
void devolver_motivo_interrupcion_a_ks();
int mmu(int direccion_logica);





int enviar_contexto_a_kernel_memory() {
    t_paquete* paquete = crear_paquete(OP_CPU_KM_CONTEXT_UPDATE, crear_buffer());
    agregar_a_paquete(paquete, &g_pid_actual, sizeof(int));
    agregar_a_paquete(paquete, &g_contexto_ejecucion->PC, sizeof(uint32_t));
    agregar_a_paquete(paquete, &g_contexto_ejecucion->AX, sizeof(uint8_t));
    agregar_a_paquete(paquete, &g_contexto_ejecucion->BX, sizeof(uint8_t));
    agregar_a_paquete(paquete, &g_contexto_ejecucion->CX, sizeof(uint8_t));
    agregar_a_paquete(paquete, &g_contexto_ejecucion->DX, sizeof(uint8_t));
    agregar_a_paquete(paquete, &g_contexto_ejecucion->EAX, sizeof(uint32_t));
    agregar_a_paquete(paquete, &g_contexto_ejecucion->EBX, sizeof(uint32_t));
    agregar_a_paquete(paquete, &g_contexto_ejecucion->ECX, sizeof(uint32_t));
    agregar_a_paquete(paquete, &g_contexto_ejecucion->EDX, sizeof(uint32_t));
    agregar_a_paquete(paquete, &g_contexto_ejecucion->SI, sizeof(uint32_t));
    agregar_a_paquete(paquete, &g_contexto_ejecucion->DI, sizeof(uint32_t));

    enviar_paquete(paquete, socket_conexion_kernel_memory);
    destruir_paquete(paquete);
    return 1;
}

void actualizar_contexto_ejecucion(t_exec_context* contexto_recibido) {
    // Aquí iría la lógica para actualizar el contexto de ejecución global del CPU con los registros recibidos en la lista de valores.
    // Se asume que los valores están en un orden específico, por ejemplo: [PC, AX, BX, CX, DX, EAX, EBX, ECX, EDX, SI, DI]
    g_contexto_ejecucion->PC = contexto_recibido->PC;
    g_contexto_ejecucion->AX = contexto_recibido->AX;
    g_contexto_ejecucion->BX = contexto_recibido->BX;
    g_contexto_ejecucion->CX = contexto_recibido->CX;
    g_contexto_ejecucion->DX = contexto_recibido->DX;
    g_contexto_ejecucion->EAX = contexto_recibido->EAX;
    g_contexto_ejecucion->EBX = contexto_recibido->EBX;
    g_contexto_ejecucion->ECX = contexto_recibido->ECX;
    g_contexto_ejecucion->EDX = contexto_recibido->EDX;
    g_contexto_ejecucion->SI = contexto_recibido->SI;
    g_contexto_ejecucion->DI = contexto_recibido->DI;
}

void* ejecutar_ciclo_intruccion(void* args) {

    //wait(sem1) nos habilita check_interrupt() cuando no hay interrupciones.
    fetch();

    //wait(sem2) //nos habilita cunado KM nos envia la instruccion.
    decode();
    //“## PID: <PID> - Ejecutando: <INSTRUCCION> - <PARAMETROS>”
    log_info(logger, "## PID: <%d> - Ejecutando: <%s> - <>", g_pid_actual, g_instruccion_actual->nombre);
    execute();

    check_interrupt();
    return NULL;
}

void fetch () {
    uint32_t pc= g_contexto_ejecucion->PC;
    t_paquete* paquete = crear_paquete(OP_CPU_KM_INSTR_REQUEST, crear_buffer());
    agregar_a_paquete(paquete, &g_pid_actual, sizeof(uint32_t));
    agregar_a_paquete(paquete, &pc, sizeof(uint32_t));
    enviar_paquete(paquete, socket_conexion_kernel_memory);
    destruir_paquete(paquete);

    // “## PID: <PID> - FETCH - Program Counter: <PROGRAM_COUNTER>”
    log_info(logger,"## PID: <%d> - FETCH - Program Counter: <%u>", g_pid_actual, pc);
    

}

void decode () {
    if (g_instruccion_actual == NULL || g_instruccion_actual->nombre == NULL) {
        log_error(logger, "Decode error: instruccion actual no inicializada");
        
    }
    char* instruccionSTR = list_get(g_instruccion_actual->tokens,0);
    int codigo_instruccion = instruccion_a_codigo(instruccionSTR); 
                                                                         // SET -> *AX* *6*
    g_instruccion_actual->opcode = codigo_instruccion;
    g_instruccion_actual->funcion = NULL;

    switch (codigo_instruccion) {
        case INSTRUCCION_NOOP:
            g_instruccion_actual->funcion = fn_instruccion_NOOP;
            break;
        case INSTRUCCION_SET:
            g_instruccion_actual->funcion = fn_instruccion_SET;
            log_info(logger, "Decode: SET");
            break;
        case INSTRUCCION_MOV_IN:
            g_instruccion_actual->funcion = fn_instruccion_MOVE_IN;
            log_info(logger, "Decode: MOV_IN");
            break;
        case INSTRUCCION_MOV_OUT:
            g_instruccion_actual->funcion = fn_instruccion_MOVE_OUT;
            log_info(logger, "Decode: MOV_OUT");
            break;
        case INSTRUCCION_SUM:
            g_instruccion_actual->funcion = fn_instruccion_SUM;
            log_info(logger, "Decode: SUM");
            break;
        case INSTRUCCION_SUB:
            g_instruccion_actual->funcion = fn_instruccion_SUB;
            log_info(logger, "Decode: SUB");
            break;
        case INSTRUCCION_JNZ:
            g_instruccion_actual->funcion = fn_instruccion_JNZ;
            log_info(logger, "Decode: JNZ");
            break;
        case INSTRUCCION_COPY_MEM:
            g_instruccion_actual->funcion = fn_instruccion_COPY_MEM;
            log_info(logger, "Decode: COPY_MEM");
            break;
        case INSTRUCCION_MUTEX_CREATE:
            g_instruccion_actual->funcion = fn_SYCALL;
            log_info(logger, "Decode: MUTEX_CREATE");
            break;
        case INSTRUCCION_MUTEX_LOCK:
            g_instruccion_actual->funcion = fn_SYCALL;
            log_info(logger, "Decode: MUTEX_LOCK");
            break;
        case INSTRUCCION_MUTEX_UNLOCK:
            g_instruccion_actual->funcion = fn_SYCALL;
            log_info(logger, "Decode: MUTEX_UNLOCK");
            break;
        case INSTRUCCION_MEM_ALLOC:
            g_instruccion_actual->funcion = fn_SYCALL;
            log_info(logger, "Decode: MEM_ALLOC");
            break;
        case INSTRUCCION_MEM_FREE:
            g_instruccion_actual->funcion = fn_SYCALL;
            log_info(logger, "Decode: MEM_FREE");
            break;
        case INSTRUCCION_SLEEP:
            g_instruccion_actual->funcion = fn_SYCALL;
            log_info(logger, "Decode: SLEEP");
            break;
        case INSTRUCCION_STDOUT:
            g_instruccion_actual->funcion = fn_SYCALL;
            log_info(logger, "Decode: STDOUT");
            break;
        case INSTRUCCION_STDIN:
            g_instruccion_actual->funcion = fn_SYCALL;
            log_info(logger, "Decode: STDIN");
            break;
        case INSTRUCCION_INIT_PROC:
            g_instruccion_actual->funcion = fn_SYCALL;
            log_info(logger, "Decode: INIT_PROC");
            break;
        case INSTRUCCION_EXIT:
            g_instruccion_actual->funcion = fn_SYCALL;
            log_info(logger, "Decode: EXIT");
            break;
        default:
            log_warning(logger, "Decode: instruccion desconocida '%s'", g_instruccion_actual->nombre);
            codigo_instruccion = -1;
            break;
    }
    
}

void execute() {
    if(g_instruccion_actual->funcion != NULL){
    g_instruccion_actual->funcion(g_instruccion_actual);
    }
    else log_info(logger, "ERROR DE EJECUCION DE LA INSTRUCCION");

}

void check_interrupt() {

    if(motivo_de_interrupcion >= 0) { //HAY INTERRUPCION
        log_info(logger, "## Interrupción recibida");
        // COPIAR Y ENVIAR TODOS LOS REGISTROS ACTUALIZADOS --> KERNEL MEMORY
        enviar_contexto_a_kernel_memory();
        // ENVIAR PID & MOTIVO DE LA INTERRUPCION --> KERNEL SHCEDULER
        devolver_motivo_interrupcion_a_ks();
        //CORTAR FLUJO
        list_destroy(g_instruccion_actual->tokens);
        motivo_de_interrupcion = -1; //RESETEAMOS EL FLAG DE INTERRUPCION


    }
    else{ //NO HAY INTERRUPCIONES 
        //PROCEDEMOS A HACER FETCH
        list_destroy(g_instruccion_actual->tokens);
        fetch();
    }

}

int instruccion_a_codigo(char* instruccion) {
    
    // La primera palabra es el opcode, el resto se parsea en decode o execute.
    int resultado;
    if (strcmp(instruccion, "NOOP") == 0) {
        resultado = INSTRUCCION_NOOP;
    } else if (strcmp(instruccion, "SET") == 0) {
        resultado = INSTRUCCION_SET;
    } else if (strcmp(instruccion, "MOV_IN") == 0) {
        resultado = INSTRUCCION_MOV_IN;
    } else if (strcmp(instruccion, "MOV_OUT") == 0) {
        resultado = INSTRUCCION_MOV_OUT;
    } else if (strcmp(instruccion, "SUM") == 0) {
        resultado = INSTRUCCION_SUM;
    } else if (strcmp(instruccion, "SUB") == 0) {
        resultado = INSTRUCCION_SUB;
    } else if (strcmp(instruccion, "JNZ") == 0) {
        resultado = INSTRUCCION_JNZ;
    } else if (strcmp(instruccion, "COPY_MEM") == 0) {
        resultado = INSTRUCCION_COPY_MEM;
    } else if (strcmp(instruccion, "MUTEX_CREATE") == 0) {
        resultado = INSTRUCCION_MUTEX_CREATE;
    } else if (strcmp(instruccion, "MUTEX_LOCK") == 0) {
        resultado = INSTRUCCION_MUTEX_LOCK;
    } else if (strcmp(instruccion, "MUTEX_UNLOCK") == 0) {
        resultado = INSTRUCCION_MUTEX_UNLOCK;
    } else if (strcmp(instruccion, "MEM_ALLOC") == 0) {
        resultado = INSTRUCCION_MEM_ALLOC;
    } else if (strcmp(instruccion, "MEM_FREE") == 0) {
        resultado = INSTRUCCION_MEM_FREE;
    } else if (strcmp(instruccion, "SLEEP") == 0) {
        resultado = INSTRUCCION_SLEEP;
    } else if (strcmp(instruccion, "STDOUT") == 0) {
        resultado = INSTRUCCION_STDOUT;
    } else if (strcmp(instruccion, "STDIN") == 0) {
        resultado = INSTRUCCION_STDIN;
    } else if (strcmp(instruccion, "INIT_PROC") == 0) {
        resultado = INSTRUCCION_INIT_PROC;
    } else if (strcmp(instruccion, "EXIT") == 0) {
        resultado = INSTRUCCION_EXIT;
    }
    return resultado;
    
}
//==========================================================
//===============FUNCIONES DE EJECUCION=====================
//==========================================================
void fn_instruccion_NOOP(t_instruccion* instruccion) {
    // No hace nada
}

void fn_instruccion_SET(t_instruccion* instruccion) {

    char* registroInvolucrado = list_get(instruccion->tokens,1);
    uint8_t* registro = registro_16bits_involucrado(registroInvolucrado); //RETORNA UN PUNTERO PARA MODIFICAR EL VALOR DEL MISMO YA SEA AX,BX... etc
    int valor = *(int*)list_get(instruccion->tokens, 2);
    *registro = valor; //ACTUALIZAMOS EL VALOR DEL REGISTRO EN CUESTION
    registro = NULL;
    
}
void fn_instruccion_SUM(t_instruccion* instruccion){
    char* registroInvolucradoA = list_get(instruccion->tokens,1);
    char* registroInvolucradoB = list_get(instruccion->tokens,2);
    uint8_t* registroA = registro_16bits_involucrado(registroInvolucradoA);
    uint8_t* registroB = registro_16bits_involucrado(registroInvolucradoB);

    *registroB = *registroB + *registroA;
    registroA = NULL;
    registroB = NULL;
}

void fn_instruccion_SUB(t_instruccion* instruccion){
    char* registroInvolucradoA = list_get(instruccion->tokens,1);
    char* registroInvolucradoB = list_get(instruccion->tokens,2);
    uint8_t* registroA = registro_16bits_involucrado(registroInvolucradoA);
    uint8_t* registroB = registro_16bits_involucrado(registroInvolucradoB);

    *registroB = *registroA - *registroB;
    registroA = NULL;
    registroB = NULL;
}



void fn_instruccion_JNZ(t_instruccion* instruccion){
    char* registroInvolucrado = list_get(instruccion->tokens,1);
    int valor = *(int*)list_get(instruccion->tokens,2);
    uint8_t* registro = registro_16bits_involucrado(registroInvolucrado);
    uint32_t* programCounter = registro_32bits_involucrado("PC");

    if(*registro != 0){
        *programCounter = valor;
        pc_se_a_modificado_por_instruccion_jnz = true;
    }
    registro = NULL;
    programCounter = NULL;
}

void fn_instruccion_COPY_MEM(t_instruccion* instruccion){
    // SI = dirección origen (de dónde lees)
    // DI = dirección destino (dónde escribís)
    // Tamaño = cantidad de bytes a copiar
    int direccion_fisica_SI;
    int direccion_fisica_DI;
    void* parametro;

    char* registroInvolucrado = list_get(instruccion->tokens,1);
    if(tipoDeRegistro(registroInvolucrado) == 1){
        parametro = registro_16bits_involucrado(registroInvolucrado);
    }else if(tipoDeRegistro(registroInvolucrado) == 2){
        parametro = registro_32bits_involucrado(registroInvolucrado);
    }

    uint32_t* registroSI = registro_32bits_involucrado("SI");
    uint32_t* registroDI = registro_32bits_involucrado("DI");

    direccion_fisica_SI = mmu(*registroSI,*parametro);
    direccion_fisica_DI = mmu(*registroDI,*parametro);

    

    //NO HAY TRADUCCION DE DIRECCION LOGICA
    //=======STEPS==============
    //1) SI -> traducir direccion a dir,fisica
    //2) pararnos ahi y copiar n bytes que numericamente se encuentra en registroInvolucrado
    //3) una vez copiado en una variable auxiliar
    //4) DI -> traducir direccion a dir.fisica
    //5) nos paramos en esa direccion y pegamos lo que hayamos copiado en "auxiliar"
    void* aux = malloc(*registro);
    memcpy(aux,memeoriaCheckpoint2 + (*registroSI),(*registro));
    memcpy(memeoriaCheckpoint2 + *registroDI,aux,(*registro));
    free(aux);
}

void fn_instruccion_MOVE_IN(t_instruccion* instruccion){
    int direccion_fisica;
    void* parametro;
    int tam;
    char* registroInvolucrado = list_get(instruccion->tokens,1);


    if(tipoDeRegistro(registroInvolucrado) == 1){
        parametro = registro_16bits_involucrado(registroInvolucrado);
        tam = 1;
    }else if(tipoDeRegistro(registroInvolucrado) == 2){
        parametro = registro_32bits_involucrado(registroInvolucrado);
        tam = 4;
    }

    uint32_t* registroSI = registro_32bits_involucrado("SI");
    

    direccion_fisica = mmu(*registroSI,tam);

    //====REQUEST A KM PARA QUE NOS TRAIGA VALOR=======
    t_paquete* paquete = crear_paquete(OP_CPU_KM_READ_MEMORY_REQUEST,crear_buffer());
    agregar_a_paquete(paquete,&direccion_fisica,sizeof(int));
    agregar_a_paquete(paquete,&(tam), sizeof(int));
    enviar_paquete(paquete,socket_conexion_kernel_memory);

    destruir_paquete(paquete);

    //espera a respuesta del valor | sincronizacion con semaforos
    sem_wait(&sem);

    *parametro = *valor_leido;

    parametro = NULL;
    registroSI = NULL;

}

void fn_instruccion_MOVE_OUT(t_instruccion* instruccion){
    int direccion_fisica;
    void* parametro;
    int tam;
    char* registroInvolucrado = list_get(instruccion->tokens,1);
    if(tipoDeRegistro(registroInvolucrado) == 1){
        parametro = registro_16bits_involucrado(registroInvolucrado);
        tam = 1;
    }else if(tipoDeRegistro(registroInvolucrado) == 2){
        parametro = registro_32bits_involucrado(registroInvolucrado);
        tam = 4;
    }

    uint32_t* registroDI = registro_32bits_involucrado("DI");

    direccion_fisica = mmu(*registroDI, tam);

    // enviar datos de escritura a km [COD_OP|DIR.FISICA|CONTENIDO A ESCRIBIR]
    t_paquete paquete = crear_paquete(OP_CPU_KM_WRITE_MEMORY_REQUEST,crear_buffer());
    agregar_a_paquete(paquete,&direccion_fisica,sizeof(int));
    agregar_a_paquete(paquete,parametro,tam);
    destruir_paquete(paquete);

    parametro = NULL;
    registroDI = NULL;

}

//====================SYCALL=============================
//=======================================================

void fn_SYCALL(t_instruccion* instruccion){

    switch (instruccion->opcode)
    {
    case INSTRUCCION_MUTEX_CREATE:{
        t_paquete* paquete = crear_paquete(OP_CPU_KS_MUTEX_CREATE_REQUEST,crear_buffer());
        agregar_a_paquete(paquete,&(instruccion->opcode),sizeof(int));
        char* parametro = list_get(instruccion->tokens,1);
        int tamParametro = strlen(parametro)+1;
        agregar_a_paquete(paquete,parametro,tamParametro);
        enviar_paquete(paquete,socket_conexion_kernel_scheduler);
        destruir_paquete(paquete);
        break;}
    case INSTRUCCION_MUTEX_LOCK:{
        t_paquete* paquete = crear_paquete(OP_CPU_KS_MUTEX_LOCK_REQUEST,crear_buffer());
        agregar_a_paquete(paquete,&(instruccion->opcode),sizeof(int));
        char* parametro = list_get(instruccion->tokens,1);
        int tamParametro = strlen(parametro)+1;
        agregar_a_paquete(paquete,parametro,tamParametro);
        enviar_paquete(paquete,socket_conexion_kernel_scheduler);
        destruir_paquete(paquete);
        break;}
    case INSTRUCCION_MUTEX_UNLOCK:{
        t_paquete* paquete = crear_paquete(OP_CPU_KS_MUTEX_UNLOCK_REQUEST,crear_buffer());
        agregar_a_paquete(paquete,&(instruccion->opcode),sizeof(int));
        char* parametro = list_get(instruccion->tokens,1);
        int tamParametro = strlen(parametro)+1;
        agregar_a_paquete(paquete,parametro,tamParametro);
        enviar_paquete(paquete,socket_conexion_kernel_scheduler);
        destruir_paquete(paquete);
        break;}
    case INSTRUCCION_MEM_ALLOC:{
        t_paquete* paquete = crear_paquete(OP_CPU_KS_MEM_ALLOC_REQUEST,crear_buffer());
        agregar_a_paquete(paquete,&(instruccion->opcode),sizeof(int));
        int parametroA = *(int*)list_get(instruccion->tokens,1);
        int parametroB = *(int*)list_get(instruccion->tokens,2);

        agregar_a_paquete(paquete,&parametroA,sizeof(int));
        agregar_a_paquete(paquete,&parametroB,sizeof(int));
        enviar_paquete(paquete,socket_conexion_kernel_scheduler);
        destruir_paquete(paquete);
        break;}
    case INSTRUCCION_MEM_FREE:{
        t_paquete* paquete = crear_paquete(OP_CPU_KS_MEM_FREE_REQUEST,crear_buffer());
        agregar_a_paquete(paquete,&(instruccion->opcode),sizeof(int));
        int parametro = *(int*)list_get(instruccion->tokens,1);

        agregar_a_paquete(paquete,&parametro,sizeof(int));
        enviar_paquete(paquete,socket_conexion_kernel_scheduler);
        destruir_paquete(paquete);
        break;}
    case INSTRUCCION_SLEEP:{
        t_paquete* paquete = crear_paquete(OP_CPU_KS_SLEEP_REQUEST,crear_buffer());
        agregar_a_paquete(paquete,&(instruccion->opcode),sizeof(int));
        int parametro = *(int*)list_get(instruccion->tokens,1);

        agregar_a_paquete(paquete,&parametro,sizeof(int));
        enviar_paquete(paquete,socket_conexion_kernel_scheduler);
        destruir_paquete(paquete);
        break;}
    case INSTRUCCION_STDOUT:{
        t_paquete* paquete = crear_paquete(OP_CPU_KS_STDOUT_REQUEST,crear_buffer());
        agregar_a_paquete(paquete,&(instruccion->opcode),sizeof(int));
        char* regA = list_get(instruccion->tokens,1);
        char* regB = list_get(instruccion->tokens,2);
        sycall_registro registroA = convertir_registro_a_enum(regA);
        sycall_registro registroB = convertir_registro_a_enum(regB);

        agregar_a_paquete(paquete,&registroA,sizeof(sycall_registro));
        agregar_a_paquete(paquete,&registroB,sizeof(sycall_registro));
        enviar_paquete(paquete,socket_conexion_kernel_scheduler);
        destruir_paquete(paquete);
        break;}
    case INSTRUCCION_STDIN:{
        t_paquete* paquete = crear_paquete(OP_CPU_KS_STDIN_REQUEST,crear_buffer());
        agregar_a_paquete(paquete,&(instruccion->opcode),sizeof(int));
        char* regA = list_get(instruccion->tokens,1);
        char* regB = list_get(instruccion->tokens,2);
        sycall_registro registroA = convertir_registro_a_enum(regA);
        sycall_registro registroB = convertir_registro_a_enum(regB);

        agregar_a_paquete(paquete,&registroA,sizeof(sycall_registro));
        agregar_a_paquete(paquete,&registroB,sizeof(sycall_registro));
        enviar_paquete(paquete,socket_conexion_kernel_scheduler);
        destruir_paquete(paquete);
        break;}
    case INSTRUCCION_INIT_PROC:{
        t_paquete* paquete = crear_paquete(OP_CPU_KS_INIT_PROC_REQUEST,crear_buffer());
        agregar_a_paquete(paquete,&(instruccion->opcode),sizeof(int));
        char* nombre_del_archivo_de_instrucciones = list_get(instruccion->tokens,1);
        int tam = strlen(nombre_del_archivo_de_instrucciones)+1;

        int prioridad = *(int*)list_get(instruccion->tokens,2);

        agregar_a_paquete(paquete,nombre_del_archivo_de_instrucciones,tam);
        agregar_a_paquete(paquete,&prioridad,sizeof(int));
        enviar_paquete(paquete,socket_conexion_kernel_scheduler);
        destruir_paquete(paquete);
        break;}
    case INSTRUCCION_EXIT:{
        t_paquete* paquete = crear_paquete(OP_CPU_KS_EXIT_REQUEST,crear_buffer());
        agregar_a_paquete(paquete,&(instruccion->opcode),sizeof(int));
        enviar_paquete(paquete,socket_conexion_kernel_scheduler);
        destruir_paquete(paquete);
        break;}

    
    default:
        log_error(logger,"ERROR CON SYCALL");
        break;
    }
}

//=======================================================




t_list* separarEnTokens (char* palabra){
    t_list* lista = list_create();
    char* sentinela = strtok(palabra, " ");

    while(sentinela != NULL){
        list_add(lista, sentinela);
        sentinela = strtok(NULL, " ");
    }
    return lista;
}

uint8_t* registro_16bits_involucrado(char*registro){
    uint8_t* registroApuntado;
    if(strcmp(registro, "AX")==0){
        registroApuntado = &(g_contexto_ejecucion->AX);
        return registroApuntado;
    }
    else if(strcmp(registro, "BX")==0){
        registroApuntado = &(g_contexto_ejecucion->BX);
        return registroApuntado;
    }
    else if(strcmp(registro, "CX")==0){
        registroApuntado = &(g_contexto_ejecucion->CX);
        return registroApuntado;
    }
    else if(strcmp(registro, "DX")==0){
        registroApuntado = &(g_contexto_ejecucion->DX);
        return registroApuntado;
    }
    else {
        log_error(logger,"No se reconocio el registro de 16bits");
        return NULL;
    }
}

uint32_t* registro_32bits_involucrado(char*registro){
    uint32_t* registroApuntado;
    if(strcmp(registro, "EAX")==0){
        registroApuntado = &(g_contexto_ejecucion->EAX);
        return registroApuntado;
    }
    else if(strcmp(registro, "EBX")==0){
        registroApuntado = &(g_contexto_ejecucion->EBX);
        return registroApuntado;
    }
    else if(strcmp(registro, "ECX")==0){
        registroApuntado = &(g_contexto_ejecucion->ECX);
        return registroApuntado;
    }
    else if(strcmp(registro, "EDX")==0){
        registroApuntado = &(g_contexto_ejecucion->EDX);
        return registroApuntado;
    }
    else if(strcmp(registro, "PC")==0){
        registroApuntado = &(g_contexto_ejecucion->PC);
        return registroApuntado;
    }
    else if(strcmp(registro, "SI")==0){
        registroApuntado = &(g_contexto_ejecucion->SI);
        return registroApuntado;
    }
    else if(strcmp(registro, "DI")==0){
        registroApuntado = &(g_contexto_ejecucion->DI);
        return registroApuntado;
    }
    else {
        log_error(logger,"no se reconocio el registro de 32bits");
        return NULL;
    }
}

int tipoDeRegistro(char* registro){

    if(strcmp(registro, "AX") == 0 ||
       strcmp(registro, "BX") == 0 ||
       strcmp(registro, "CX") == 0 ||
       strcmp(registro, "DX") == 0){
        return 1;
    }

    if(strcmp(registro, "EAX") == 0 ||
       strcmp(registro, "EBX") == 0 ||
       strcmp(registro, "ECX") == 0 ||
       strcmp(registro, "EDX") == 0){
        return 2;
    }

    return -1;
}

sycall_registro convertir_registro_a_enum(char* registro){
    if(strcmp(registro,"AX")==0){
        return reg_AX;
    }
    else if(strcmp(registro,"BX")==0){
        return reg_BX;
    }
    else if(strcmp(registro,"CX")==0){
        return reg_CX;
    }
    else if(strcmp(registro,"DX")==0){
        return reg_DX;
    }
    else if(strcmp(registro,"EAX")==0){
        return reg_EAX;
    }
    else if(strcmp(registro,"EBX")==0){
        return reg_EBX;
    }
    else if(strcmp(registro,"ECX")==0){
        return reg_ECX;
    }
    else if(strcmp(registro,"EDX")==0){
        return reg_EDX;
    }else {
        log_error(logger,"NO SE RECONOCIO EL REGISTRO");
        return -1;
        
    }
}

void actualizarPC(){
    if(pc_se_a_modificado_por_instruccion_jnz == false){
        g_contexto_ejecucion->PC++;
    }
    //SI EJECUTO UNA INSTRUCCION JNZ RESETEAMOS EL FLAG NUEVAMENTE DE TRUE -> FALSE
    else pc_se_a_modificado_por_instruccion_jnz = false;
    
}

void devolver_motivo_interrupcion_a_ks(){
    t_paquete* paquete = crear_paquete(OP_CPU_KS_QUANTUM, crear_buffer());
    agregar_a_paquete(paquete,&g_pid_actual,sizeof(uint32_t));
    agregar_a_paquete(paquete, &motivo_de_interrupcion,sizeof(t_motivo_interrupcion));
    enviar_paquete(paquete, socket_conexion_kernel_scheduler);
    destruir_paquete(paquete);
}

int mmu(int direccion_logica, int tam_a_leer_o_escribir){
    int segmento;
    int desplazamiento;
    segment* segmento_actual;
    int direccion_fisica;

    int tam_max_segment = config_get_int_value(config,"SEGMENT_MAX_SIZE");

    segmento = floor(direccion_logica/tam_max_segment);
    desplazamiento = direccion_logica % tam_max_segment;
    segmento_actual = list_get(tabla_de_segmentos,segmento);

    // verificacion de #SEGMENT FAULT
    if(desplazamiento + tam_a_leer_o_escribir < segmento_actual->limite){
        direccion_fisica = segmento_actual->base + desplazamiento;
        return direccion_fisica;
    }else {
        log_error(logger,"#SEGMENT FAULT");
        t_paquete* paquete = crear_paquete(OP_SEGMENT_FAULT, crear_buffer());
        agregar_a_paquete(paquete, &(g_pid_actual), sizeof(uint32_t));
        enviar_paquete(paquete,socket_conexion_kernel_scheduler);
        destruir_paquete(paquete);

        enviar_contexto_a_kernel_memory(); 



        return -1;
    }
    

    

}



=======
>>>>>>> main
#endif