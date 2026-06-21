#ifndef tipos_km_H
#define tipos_km_H

#include "protocolo.h"

typedef enum {
    BEST_FIT,
    WORST_FIT
} e_algoritmo_asignacion;

typedef struct {
    int socket_conexion;
    int size_block;
    int size_total;
} t_swap;

//SEGMENTOS
typedef struct {
    int id_segmento;
    int id_proceso;
    int base_fisica; //direccion fisica global.
    int size;
}t_segmento;

typedef enum {
    KM_SEGMENTO_OK = 1,
    KM_SEGMENTO_PROCESO_NO_EXISTE = -1,
    KM_SEGMENTO_TAMANIO_INVALIDO = -2,
    KM_SEGMENTO_SIN_MEMORIA = -3,
    KM_SEGMENTO_REQUIERE_COMPACTACION = -4,
    KM_SEGMENTO_YA_EXISTE = -5
} t_rta_creacion_segmento;

typedef enum {
    KM_DELETE_SEGMENTO_OK = 1,
    KM_DELETE_SEGMENTO_PROCESO_NO_EXISTE = -1,
    KM_DELETE_SEGMENTO_NO_EXISTE = -2
} t_rta_eliminacion_segmento;

typedef enum {
    KM_FINALIZAR_PROCESO_OK = 1,
    KM_FINALIZAR_PROCESO_NO_EXISTE = -1
} t_rta_finalizacion_proceso;

typedef enum {
    KM_SUSPENDER_PROCESO_OK = 1,
    KM_SUSPENDER_PROCESO_NO_EXISTE = -1,
    KM_SUSPENDER_PROCESO_SWAP_NO_CONECTADO = -2,
    KM_SUSPENDER_PROCESO_SIN_ESPACIO_SWAP = -3,
    KM_SUSPENDER_PROCESO_ERROR_SWAP = -4
} t_rta_suspension_proceso;

typedef enum {
    KM_DESUSPENDER_PROCESO_OK = 1,
    KM_DESUSPENDER_PROCESO_NO_EXISTE = -1,
    KM_DESUSPENDER_PROCESO_NO_ESTA_SUSPENDIDO = -2,
    KM_DESUSPENDER_PROCESO_SWAP_NO_CONECTADO = -3,
    KM_DESUSPENDER_PROCESO_SIN_MEMORIA = -4,
    KM_DESUSPENDER_PROCESO_REQUIERE_COMPACTACION = -5,
    KM_DESUSPENDER_PROCESO_ERROR_SWAP = -6
} t_rta_desuspension_proceso;

typedef struct {
    //int PID; se supone que esta el la clave del diccionario, no hace falta que esté acá también, pero si se quiere poner no hay problema.
    char* path_instrucciones;
    t_exec_context* contexto_exec;
    t_list* segmentos; // Lista de t_segmentos, cada uno con id_segmento, id_proceso, base_fisica y size.
}t_pcb_memoria;

typedef struct {
    t_list* instrucciones; // Lista de instrucciones (char*)
    int cantidad;
} t_programa;

typedef struct {
    int id;
    int socket_conexion; //socket de conexión con el memory stick.
    int size_memoria; //cantidad de memoria total que tiene la memoria.
    int base_fisica; //direccion global de la memoria, es donde comienza el stick.
} t_memory_stick;

typedef struct {
    int cant_memory_sticks;
    t_list* lista_sticks; // Lista de t_memory_stick, cada uno con su id, socket de conexión, cantidad de memoria y dirección física global.
    int cant_segmentos;
    t_list* segmentos;
    int total_physical_memory;
}t_physical_memory;

typedef struct {
    int pid;
    int id_segmento;
    int size_segmento;
    int cantidad_bloques;
    t_list* bloques_swap; // Lista de int*
} t_segmento_en_swap;

#endif