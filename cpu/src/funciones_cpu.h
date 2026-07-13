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
void actualizarPC();
int mmu(int direccion_logica, int tam_a_leer_o_escribir);
int tipoDeRegistro(char* registro);

info_server* lista_de_stick_filter(t_list* lista_de_sticks ,int direccion_fisica);
void* leer_datos_de_memoria(info_server* stick_actual ,int offset,int tamanio_de_contenido);
int escribir_datos_en_memoria(info_server* stick_actual, int offset, void* datos, int tamanio);

//void hilo_por_cada_stick(t_list* lista);

#endif