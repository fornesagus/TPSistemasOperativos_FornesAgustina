#ifndef FUNCIONES_CPU_H
#define FUNCIONES_CPU_H

#include "cpu.h"
#include "estructuras_cpu.h"

void actualizar_contexto_ejecucion(t_exec_context* contexto_recibido);
//FUNCIONES DE EJECUCION DE INSTRUCCIONES
int instruccion_a_codigo(char* instruccion);
t_list* separarEnTokens (char* palabra);

void incrementarPC();
int mmu(int direccion_logica, int tam_a_leer_o_escribir);

uint8_t* obtener_registro_8_bits(const char* nombre_registro);
uint32_t* obtener_registro_32_bits(const char* nombre_registro);
t_tamanio_registro obtener_tamanio_registro(const char* nombre_registro);
bool leer_registro(const char* nombre_registro, uint32_t* valor);
bool escribir_registro(const char* nombre_registro, uint32_t valor);

//MEMORIA
t_memory_stick* get_memory_stick_por_direccion(int dir_fisica) ;

int read_memory(int dir_fisica, int size_read, void* buffer_resultado);
int read_in_memory_stick(t_memory_stick* stick, int dir_fisica, int size, void* buffer_resultado);

int write_memory(int dir_fisica,int size, void* buffer_datos);
int write_in_memory_stick(t_memory_stick* stick, int dir_fisica, int size, void* buffer_datos);


#endif