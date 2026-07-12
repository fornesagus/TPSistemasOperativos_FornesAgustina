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

typedef struct
{
    int size;
    void *stream;
} t_buffer;

typedef enum
{
    INTERRUPT_QUANTUM=1,
    INTERRUPT_PREEMTION,
    INTERRUPT_COMPACTATION,
    INTERRUPT_SYSCALL
} t_motivo_interrupcion;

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

typedef enum
{

    /*
        1. Convención de nombres:

            - KM → Kernel Memory
            - KS → Kernel Scheduler
            - SW → Swap
            - MS → Memory Stick
            - CPU → CPU
            - IO → IO

        2. Convencion de formato de opcodes:

            - OP_<ORIGEN><DESTINO><ACCIÓN> // paquete=[dato1,dato2,...]

        3. Sufijos:

            - _RESP → respuesta al pedido del usuario.
            - _ACK → confirma recepcion.
            - _DONE → confirma operación finalizada.
            - _FAIL → la operacion fallo.
    */

    // KM <-> CPU
    // Pedido de instrucciones
    OP_CPU_KM_INSTR_REQUEST = 1,  // paquete = [PID,PC]
    OP_KM_CPU_INSTR_REQUEST_RESP, // paquete  = [instruccion]

    OP_CPU_KM_CPU_ID_SEND, // envia id del cpu

    OP_CPU_KM_SET_CONTEXTO, // paquete = [pid, [PC, AX, BX, CX, DX, EAX, EBX, ECX, EDX, SI, DI] ]
    OP_KM_CPU_SET_CONTEXTO_DONE,

    OP_CPU_KM_SEGMENT_REQUEST, // [base, limite]
    OP_CPU_KM_SEGMENT_REQUEST_RESP,

    // Para ver ESpacio libre
    OP_CPU_KM_GET_FREE,
    OP_KM_CPU_FREE_RESP,

    // CPU -> MS
    OP_CPU_MS_REGISTER, //[id_cpu]
    OP_CPU_MS_READ, // paquete = [offset, tamaño a leer]
    OP_MS_CPU_READ_RESP, // paquete [valor leido]
    OP_CPU_MS_WRITE, //paquete = [offset, tamaño a escribir, CONTENIDO]
    OP_MS_CPU_WRITE_RESP, // paquete = [(1) significa que se escribio bine] o [(0) problema con la escritura]

    // solicitud de contexto
    OP_CPU_KM_CONTEXT_REQUEST,      // paquete = [PID]
    OP_KM_CPU_CONTEXT_REQUEST_RESP, // paquete = [ [PC,AX, BX, CX, DX, EAX, EBX, ECX, EDX, SI, DI] ] (todos los registros)

    // envio de contexto actualizado
    OP_CPU_KM_CONTEXT_UPDATE, // paquete = [pid, PC, AX, BX, CX, DX, EAX, EBX, ECX, EDX, SI, DI]

    // CPU <-> Kernel Scheduler--------------------------------------------------------
    
    //DISPATCH
    OP_KS_CPU_DISPATCH, //paquete= [pid]

    //ID del CPU
    OP_CPU_KS_CPU_ID_SEND,


    //INTERRUPCIONES

    OP_CPU_KS_INTERRUPT_SYSCALL,//paquete = [pid] 
    OP_CPU_KS_INTERRUPT_QUANTUM, //paquete = [pid]
    OP_CPU_KS_INTERRUPT_PREEMTION, //paquete=[pid,pid_best]
    OP_CPU_KS_INTERRUPT_COMPACTATION,//paquete=[pid]

    
    OP_KS_CPU_INTERRUPT_QUANTUM,//paquete = []
    OP_KS_CPU_INTERRUPT_PREEMTION,//paquete=[pid_best]
    OP_KS_CPU_INTERRUPT_COMPACTATION,//paquete=[]

    //CPU->KM | KM->CPU PEDIR VALORES A KERNEL MEMORY
    OP_CPU_KM_READ_MEMORY_REQUEST,
    OP_CPU_KM_READ_MEMORY_REQUEST_RESP,
    OP_CPU_KM_WRITE_MEMORY_REQUEST,
    OP_CPU_KM_WRITE_MEMORY_REQUEST_RESP,

    // Para mandar sycall al KS
    OP_CPU_KS_MUTEX_CREATE_REQUEST,
    OP_CPU_KS_MUTEX_LOCK_REQUEST,
    OP_CPU_KS_MUTEX_UNLOCK_REQUEST,
    OP_CPU_KS_MEM_ALLOC_REQUEST,
    OP_CPU_KS_MEM_FREE_REQUEST,
    OP_CPU_KS_SLEEP_REQUEST,
    OP_CPU_KS_STDOUT_REQUEST,
    OP_CPU_KS_STDIN_REQUEST,
    OP_CPU_KS_INIT_PROC_REQUEST, // paquete = [programa/nombre_archivo,prioridad, pid_actual]
    OP_CPU_KS_EXIT_REQUEST,


    //=== KS <-> KM ===
    OP_KM_KS_MEMORY_CORRUPTION, // Se desconectó un Memory Stick
    OP_KM_KS_SEG_FAULT,
    OP_KM_KS_MEMORY_ERROR,

    ///Lectura
    OP_KS_KM_READ,// paquete = [pid, size_a_leer, dir_fisica].
    OP_KM_KS_READ_RESP, //paquete = [pid, valor_leido].

    /// Escritura
    OP_KS_KM_WRITE,//paquete = [pid, texto_a_escribir, dir_fisica]
    OP_KM_KS_MEMORY_WRITE_DONE, //paquete = [pid]

    // Lectura memoria
    OP_KS_KM_MEMORY_READ,      // paquete=[pid, direccion_logica, size_a_leer] → respuesta con paquete = [datos_leidos]
    
    OP_KS_KM_NEW_PROCESS,      // paquete = [pid, path_proceso]
    OP_KM_KS_NEW_STICK_MEMORY, // paquete = [size_memoria]

    // Operaciones con procesos
    OP_KS_KM_CREATE_SEGMENT_REQUEST, // paquete = [id_segmento, size_segmento, id_proceso]
    OP_KM_KS_CREATE_SEGMENT_RESP,    // Paquete = [t_rta_creacion_segmento] (un num)
    OP_KS_KM_DELETE_SEGMENT_REQUEST, // paquete = [id_segmento, id_proceso]
    OP_KM_KS_DELETE_SEGMENT_RESP,    // paquete = [t_rta_eliminacion_segmento]
    OP_KS_KM_FINISH_PROCESS_REQUEST, // paquete = [pid]
    OP_KM_KS_FINISH_PROCESS_RESP,    // paquete = [t_rta_finalizacion_proceso]

    //Suspension de proceso
    OP_KS_KM_SUSPEND_PROCESS_REQUEST, // paquete = [pid]
    OP_KM_KS_SUSPEND_PROCESS_RESP,    // paquete = [t_rta_suspension_proceso]

    //Desuspension de proceso
    OP_KS_KM_DESUSPEND_PROCESS_REQUEST,  // paquete = [pid]
    OP_KM_KS_DESUSPEND_PROCESS_RESP,     // paquete = [t_rta_desuspension_proceso]

    // Compactacion
    OP_KM_KS_COMPACTACION_REQUEST,
    OP_KS_KM_COMPACTACION_READY,
    OP_KM_KS_COMPACTACION_FINISHED,

    
    
    OP_KS_KM_MEMORY_WRITE,
    OP_KM_MS_MEMORY_WRITE,      // paquete = [dir_fisica, size_a_escribir , datos_a_escribir]
    OP_MS_KM_WRITE_ACK,  // Respuesta de escritura OK
    OP_MS_KM_WRITE_FAIL, // escritura fallida

    OP_KM_MS_READ,      // paquete = [dir_fisica, size_a_leer]
    OP_MS_KM_READ_RESP, // Devuele un paquete con los datos leidos
    OP_MS_KM_READ_FAIL, // Lectura fallida

    OP_KM_MS_REGISTER_RESP, // [id_stick, base_fisica, size_memoria]
    //Creacion de memoria.
    OP_KS_KM_SEGMENT_CREATE_REQUEST,// paquete = [pid, id_segmento, size_segmento]
    OP_KM_KS_SEGMENT_CREATE_DONE,// paquete = [pid]
    OP_KM_KS_SEGMENT_CREATE_FAIL,//paquete = [pid]
    OP_KM_KS_COMPACT_MEMORY_REQUEST,//paquete = [--] //KM indica a KS que quiere compactar
    OP_KS_KM_COMPACT_MEMORY_READY,//paquete = [--] //KS indica a KM que puede compactar.
    OP_KM_KS_COMPACT_MEMORY_DONE,//paquete = [--] //KM indica a KS que finalizo compactacion.
    //Liberacion de memoria
    OP_KS_KM_SEGMENT_FREE_REQUEST,//paquete = [pid, id_segmento]
    OP_KM_KS_MEM_FREE_DONE,

    //desuspension de proceso
    OP_KS_KM_UNSUSPENDED_PROCESS_REQUEST,
    OP_KM_KS_UNSUSPEND_PROCESS_DONE,
    OP_KM_KS_UNSUSPEND_PROCESS_FAIL,
    //KS <-> SWAP
    OP_SW_KS_SIZE, // paquete = [size_total_swap, size_block_swap]
    OP_KS_KM_SUSPENDED_PROCESS,
    // de MS a KM
    OP_MS_KM_SIZE, // paquete = [size_memoria del stick]

    // IO <-> Kernel Scheduler
    OP_KS_IO_STDIN, //paquete = [pid,tamanio_texto_a_obtener]
    OP_IO_KS_STDIN_RESP,//paquete = [pid,texto_obtenido]

    OP_KS_IO_STDOUT, //paquete = [pid,texto_a_mostrar]
    OP_IO_KS_STDOUT_DONE,//paquete = [pid]

    OP_KS_IO_SLEEP, //paquete = [pid, sleep_ms]
    OP_IO_KS_SLEEP_DONE, //paquete = [pid]

    OP_IO_KS_REGISTER,

    // SWAP <-> KM
    OP_SW_KM_INIT,            // paquete = [size_block_swap, size_total_swap]
    OP_KM_SW_LECTURA_BLOQUE,       // paquete = [nro_bloque]
    OP_SW_KM_LECTURA_BLOQUE_RESP,  // paquete = [datos_bloque]
    OP_KM_SW_ESCRITURA_BLOQUE,     // paquete = [nro_bloque, datos_bloque]
    OP_SW_KM_ESCRITURA_BLOQUE_ACK, // paquete = [nro_bloque]
    OP_SW_KM_SIZE,
    // Para manejar desconecion 
    OP_MS_DISCONNECT,

  


    // segment fault
    OP_SEGMENT_FAULT,

    // mandar pid cpu -> ks por sycall

    OP_CPU_KM_STICKS_REQUEST_RESP, // paquete = [STICK1|STICK2|STICK2.....]
   


} op_code;

//=====registros a pasar en sycall STDIN y STDOUT
typedef enum
{
    reg_AX,
    reg_BX,
    reg_CX,
    reg_DX,
    reg_EAX,
    reg_EBX,
    reg_ECX,
    reg_EDX
} sycall_registro;

typedef struct
{
    op_code codigo_operacion;
    t_buffer *buffer;
} t_paquete;

// ---------- funciones básicas ----------

// Lee el código de operación del socket.
int recibir_cod_op(int socket_cliente);

// Envía un código de operación por el socket.
int enviar_cod_op(int socket_cliente, int cod_op);

// Envia un código de operación por el socket y retorna el resultado de la operación de envío (cantidad de bytes enviados o -1 en caso de error).
int enviar_cod_op(int socket, int cod_op);

// Envia un código de operación por el socket y retorna el resultado de la operación de envío (cantidad de bytes enviados o -1 en caso de error).
int enviar_cod_op(int socket, int cod_op);

// Crea un buffer vacío.
t_buffer *crear_buffer();

// Crea un paquete con código y buffer.
t_paquete *crear_paquete(op_code cod_op, t_buffer *buffer);

// Agrega un valor al paquete.
void agregar_a_paquete(t_paquete *paquete, void *valor, int tamanio);

// Recibe un buffer completo desde el socket.
t_buffer *recibir_buffer(int conexion);

// Serializa un paquete para envío.
void *serializar_paquete(t_paquete *paquete);

// Envía un paquete por socket.
void enviar_paquete(t_paquete *paquete, int conexion);

// Libera un buffer.
void destruir_buffer(t_buffer *buffer);

// Libera un paquete.
void destruir_paquete(t_paquete *paquete);

// Recibe un paquete completo desde el socket. Importante hacer despues de recibir el código de operación para saber qué tipo de paquete se espera recibir.
t_list *recibir_paquete(int socket_cliente);

void *serializar_t_exec_context(t_exec_context *registros);

t_exec_context *deserializar_t_exec_context(void *stream);

#endif