#ifndef PROTOCOLO_H
#define PROTOCOLO_H

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include "commons/collections/list.h"
#include "commons/log.h"
#include "commons/string.h"
#include "conexion.h"




typedef enum {

    /*
    OP_<ORIGEN><DESTINO><ACCIÓN>   
    Se diferencian operaciones y respuestas mediante sufijos estándar:

    _RESP → respuesta
    _ACK → confirmación
    _DONE → operación finalizada
    _FAIL → error


    KM → Kernel Memory
    KS → Kernel Scheduler
    SW → Swap
    MS → Memory Stick
    CPU → CPU
    IO → IO 
    */



    // CPU <-> Memory Stick
    OP_CPU_MS_READ,
    OP_MS_CPU_READ_RESP,
    OP_CPU_MS_WRITE,
    OP_MS_CPU_WRITE_RESP,
    
    
    // CPU <-> Kernel Scheduler
    OP_KS_CPU_DISPATCH,
    OP_KS_CPU_INTERRUPT_CLOCK,  

    OP_CPU_KS_EXIT,
    OP_CPU_KS_SLEEP,           
    OP_CPU_KS_STDIN,           
    OP_CPU_KS_STDOUT,
    OP_CPU_KS_IO,
    OP_CPU_KS_PAGE_FAULT,
    OP_CPU_KS_INIT_PROC,       
    OP_CPU_KS_MUTEX_CREATE,    
    OP_CPU_KS_MUTEX_LOCK,      
    OP_CPU_KS_MUTEX_UNLOCK,    
    OP_CPU_KS_QUANTUM,    // CPU devuelve proceso por interrupción de quantum

    // CPU <-> kernel Memory

    //

    // Kernel Scheduler <-> Kernel Memory
    OP_KS_KM_ALLOC,
    OP_KM_KS_ALLOC_RESP,
    OP_KS_KM_FREE,
    OP_KM_KS_FREE_RESP,  
    OP_KS_KM_CREATE_PROCESS,
    OP_KM_KS_CREATE_PROCESS_ACK,
    
    
    // IO <-> Kernel Scheduler
    OP_KS_IO_STDIN,
    OP_KS_IO_STDIN_RESP,
    OP_KS_IO_STDOUT,
    OP_IO_STDOUT_DONE,
    OP_KS_IO_SLEEP,
    OP_KS_IO_SLEEP_DONE,

    // Swap <-> Kernel Memory
    OP_KM_SW_LECTURA_BLOQUE,
    OP_SW_KM_ESCRITURA_BLOQUE_ACK,
    OP_SW_KM_LECTURA_BLOQUE_RESP,
    OP_KM_SW_ESCRITURA_BLOQUE,

    
    //Memory stick <-> Kernel Memory
  


} op_code;

typedef struct
{
    int size;
    void* stream;
} t_buffer;


typedef struct
{
    op_code codigo_operacion;
    t_buffer* buffer;
} t_paquete;


// ---------- funciones básicas ----------

// Lee el código de operación del socket.
int recibir_cod_op(int socket_cliente);

// Envía un código de operación por el socket.
int enviar_cod_op(int socket_cliente, int cod_op);

// Crea un buffer vacío.
t_buffer* crear_buffer();

// Crea un paquete con código y buffer.
t_paquete* crear_paquete(op_code cod_op, t_buffer* buffer);

// Agrega un valor al paquete.

void agregar_a_paquete(t_paquete* paquete, void* valor, int tamanio);

// Recibe un buffer completo desde el socket.
t_buffer* recibir_buffer(int conexion);

// Serializa un paquete para envío.
void* serializar_paquete(t_paquete* paquete);

// Envía un paquete por socket.
void enviar_paquete(t_paquete* paquete, int conexion);

// Libera un buffer.
void destruir_buffer(t_buffer* buffer);

// Libera un paquete.
void destruir_paquete(t_paquete* paquete);

//Recibe un paquete completo desde el socket. Importante hacer despues de recibir el código de operación para saber qué tipo de paquete se espera recibir.
t_list* recibir_paquete(int socket_cliente);

#endif