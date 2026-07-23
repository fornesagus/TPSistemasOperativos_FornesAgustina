#ifndef UTILS_KM_H
#define UTILS_KM_H

#include <stdbool.h>
#include <math.h>
#include "protocolo.h"
#include "kernel_conexiones.h"
#include "kernel_memory.h"
#include "tipos_km.h"

typedef enum {
    MEMORY_ACCESS_OK,
    MEMORY_ACCESS_SEG_FAULT,
    MEMORY_ACCESS_ERROR
} t_acceso_memory_resultado;


int get_algoritmo_asignacion_from_string(const char* algoritmo_str);
int algoritmo_best_fit(int size_segmento) ;
int algoritmo_worst_fit(int size_segmento);

//carga en memoria las instrucciones del archivo de pseudocódigo del proceso:
int cargar_instrucciones_a_programa(t_programa* programa, char* path_instrucciones, t_log* logger);

char* obtener_instruccion(int pid, int pc, t_log* logger);

t_exec_context* obtener_contexto_ejecucion(int pid, t_log* logger);
//void actualizar_contexto_ejecucion(int pid, t_exec_context* contexto_actualizado, t_log* logger);
bool actualizar_contexto_ejecucion(int pid, t_exec_context* contexto_actualizado, t_log* logger);

void agregar_memoria_a_lista(t_list* valores_paquete, t_log* logger, int socket_cliente);
int add_memory_stick(t_memory_stick* new_memory_stick);

int add_segmento_a_physical_memory(t_segmento* segmento);
int add_segmento_a_proceso (t_segmento* segmento, int id_proceso);

t_segmento* find_segmento_de_proceso(int pid, int id_segmento);

t_rta_creacion_segmento crear_segmento_a_proceso (int id_segmento, int size_segmento, int id_proceso);
t_rta_eliminacion_segmento eliminar_segmento_de_proceso(int id_segmento, int id_proceso);
t_rta_finalizacion_proceso finalizar_proceso(int pid);
t_rta_suspension_proceso suspender_proceso(int pid, t_log* logger);
t_rta_desuspension_proceso desuspender_proceso(int pid, t_log* logger);
bool proceso_esta_suspendido(int pid);
void revisar_solicitudes_pendientes(t_log* logger);


int memoria_ocupada_total();
int memoria_libre_total();
bool hay_memoria_total_para(int size_segmento);

int buscar_hueco_libre(int size_segmento);
bool segmento_menor_base(void* a, void* b);
bool matchea_segmento_id(t_segmento* segmento, int id_segmento);

void informar_resultado_suspension(t_rta_suspension_proceso, int pid, t_log* logger);
void informar_resultado_desuspension(t_rta_desuspension_proceso, int pid, t_log* logger);


// INICIALIZADORES Y CONSTRUCTORES
// *_create: crea e inicializa la estructura a partir de parámetros.
// *_new: crea e inicializa la estructura con valores por defecto.

t_pcb_memoria* t_pcb_memoria_new();
void t_pcb_memoria_destroy(t_pcb_memoria* pcb);

t_exec_context* t_exec_context_new();

t_programa* t_programa_new();

void t_programa_destroy(t_programa* programa);
t_physical_memory* t_physical_memory_new();



t_memory_stick* t_memory_stick_create(
    int socket_conexion,
    char* ip,
    char* puerto,
    int size_memoria,
    int base_fisica
);

t_physical_memory* t_physical_memory_new();
void t_physical_memory_destroy(t_physical_memory* physical_memory);

t_swap* t_swap_create (int socket_conexion, int size_total, int size_block);
t_segmento* t_segmento_create(int id_segmento, int id_proceso, int size, int base_fisica);

extern t_list* solicitudes_pendientes_memoria;
extern pthread_mutex_t mutex_solicitudes_pendientes;
void revisar_solicitudes_pendientes(t_log* logger);

typedef struct {
    int id_proceso;
    int id_segmento;
    int size_segmento;
    int socket_scheduler;
} t_solicitud_pendiente;

t_acceso_memory_resultado read_in_memory(int pid, int dir_logica, int size, void* buffer_datos, t_log* logger);
t_acceso_memory_resultado write_in_memory(int pid, int dir_logica, int size, void* buffer_datos, t_log* logger);

//Funciones internas del Km. Trabajan con dirección física global. Sirven para cruzar Memory Sticks y para compactación.
t_acceso_memory_resultado read_physical_memory(int dir_fisica, int size, void* buffer_datos, t_log* logger);
t_acceso_memory_resultado write_physical_memory(int dir_fisica, int size, void* buffer_datos, t_log* logger);

//enviar y recibir paquetes con la info necesaria para que MS realice la operacion
int write_in_memory_stick(t_memory_stick* stick, int dir_fisica, void* buffer_datos, int size);
int read_in_memory_stick(t_memory_stick* stick, int dir_fisica, void* buffer_salida, int size);

//Compactación
int compactar_memoria(t_log* logger);

//OPERACIONES SWAP
//suspension
int cantidad_bloques_necesarios(int size_segmento);
t_list* reservar_bloques_swap(int bloques);
void liberar_bloques_swap(t_list* bloques);
int escribir_bloque_en_swap(int nro_bloque, void* datos_bloque);
int copiar_segmento_a_swap(t_segmento* segmento, t_list* bloques, t_log* logger);
//desuspension
t_list* obtener_segmentos_swap_de_proceso(int pid);
int leer_bloque_de_swap(int nro_bloque, void* buffer_bloque);
int restaurar_segmento_desde_swap(t_segmento_en_swap* segmento_swap, int base_fisica, t_log* logger);
void liberar_reservas_memoria_principal(t_list* reservas);
//finalizacion de proceso
void liberar_segmentos_swap_de_proceso(int pid);
void destruir_segmento_en_swap(t_segmento_en_swap* segmento_swap);

#endif