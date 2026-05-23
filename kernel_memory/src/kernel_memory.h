#ifndef KERNEL_MEMORY_H
#define KERNEL_MEMORY_H
#include <pthread.h>
#include <unistd.h>

#include <stdio.h>
#include <stdlib.h>
#include <commons/log.h>
#include <commons/config.h>

#include "conexion.h"
#include "protocolo.h"

typedef struct {
    int socket_conexion;
    int size_block;
    int size_total;
} t_swap;

typedef struct {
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
} t_registros_cpu;
typedef struct {
    int id;
    int base;//direccion fisica global.
    int size;
}t_segmento;

typedef struct {
    //int PID; se supone que esta el la clave del diccionario, no hace falta que esté acá también, pero si se quiere poner no hay problema.
    char* path_instrucciones;
    t_registros_cpu registros;
    t_list* segmentos; // Lista de t_segmentos, cada uno con base y size.
}t_pcb_memoria;



typedef struct {
    t_list* instrucciones; // Lista de instrucciones (char*)
    int cantidad;
} t_programa;

typedef struct {
    int id;
    int socket_conexion; //socket de conexión con el memory stick.
    int size_memoria; //cantidad de memoria total que tiene la memoria.
    int base_global; //direccion global de la memoria, es donde comienza el stick.
    
} t_memory_stick;



void agregar_instrucciones_a_diccionario(int pid, char* path, t_log* logger);
char* obtener_instruccion(int pid, int pc, t_log* logger);
void enviar_intruccion_a_cpu(int socket, t_log* logger, char* instruccion);
void enviar_contexto_a_cpu(int socket, t_log* logger, t_registros_cpu* registros);
t_registros_cpu* obtener_contexto_ejecucion(int pid, t_log* logger);
void actualizar_contexto_ejecucion(int pid, t_registros_cpu* registros, t_log* logger);
void agregar_memoria_a_lista(t_list* valores_paquete, t_log* logger, int socket_cliente);
void* serializar_t_registros_cpu (t_registros_cpu* registros);
t_registros_cpu* deserializar_t_registros_cpu (void* stream) ;

extern t_dictionary* diccionario_procesos; 
extern t_dictionary* diccionario_instrucciones;

//estructura para mandar argumentos al hilo de atención a clientes, que incluye el socket del cliente y el logger.
typedef struct {
    int socket_cliente;
    t_log* logger;
} t_cliente_args;



#endif