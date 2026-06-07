#ifndef UTILS_KM_H
#define UTILS_KM_H

#include "protocolo.h"
#include "kernel_conexiones.h"
#include "kernel_memory.h"
#include "tipos_km.h"

int cargar_instrucciones_a_programa(t_programa* programa, char* path_instrucciones, t_log* logger);
char* obtener_instruccion(int pid, int pc, t_log* logger);
void enviar_intruccion_a_cpu(int socket, t_log* logger, char* instruccion);
t_exec_context* obtener_contexto_ejecucion(int pid, t_log* logger);
void actualizar_contexto_ejecucion(int pid, t_exec_context* contexto_actualizado, t_log* logger);
void agregar_memoria_a_lista(t_list* valores_paquete, t_log* logger, int socket_cliente);
int add_memory_stick(t_memory_stick* new_memory_stick);
int add_segmento_a_physical_memory(t_segmento* segmento);
int add_segmento_a_proceso (t_segmento* segmento, int id_proceso);
t_segmento* crear_segmento_de_proceso (int id_segmento, int size_segmento, int id_proceso);

//Inicializadores y Constructores

t_pcb_memoria* t_pcb_memoria_create();
t_exec_context* t_exec_context_create();
t_programa* t_programa_create();
t_physical_memory* t_physical_memory_create();
t_memory_stick* t_memory_stick_new(int socket_conexion, int size_memoria, int base_fisica);
t_swap* t_swap_new (int socket_conexion, int size_total, int size_block);
t_segmento* t_segmento_create(int id_segmento, int id_proceso, int size, int base_fisica);



#endif