#ifndef FUNCIONES_CPU_H
#define FUNCIONES_CPU_H

#include "cpu.h"
#include "estructuras_cpu.h"
extern bool pc_se_a_modificado_por_instruccion_jnz;
extern t_config* config;
extern t_exec_context* g_contexto_ejecucion;
extern t_log* logger;

void actualizar_contexto_ejecucion(t_exec_context* contexto_recibido);
//FUNCIONES DE EJECUCION DE INSTRUCCIONES
int instruccion_a_codigo(char* instruccion);
t_list* separarEnTokens (char* palabra);
uint8_t* registro_16bits_involucrado(char*registro);
uint32_t* registro_32bits_involucrado(char*registro);
sycall_registro convertir_registro_a_enum(char* registro);
void incrementarPC();
int mmu(int direccion_logica, int tam_a_leer_o_escribir);
int tipoDeRegistro(char* registro);
//MEMORIA
t_memory_stick* get_memory_stick_por_direccion(int dir_fisica) ;

int read_memory(int dir_fisica, int size_read, void* buffer_resultado);
int read_in_memory_stick(t_memory_stick* stick, int dir_fisica, int size, void* buffer_resultado);

int write_memory(int dir_fisica,int size, void* buffer_datos);
int write_in_memory_stick(t_memory_stick* stick, int dir_fisica, int size, void* buffer_datos);

bool obtener_valor_registro(char* nombre_registro, uint32_t* valor);

#endif