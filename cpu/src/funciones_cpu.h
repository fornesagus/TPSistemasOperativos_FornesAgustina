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
void hilo_por_cada_stick(t_list* lista);
void* peticion_de_datos_a_memoria(info_server* stick_actual ,int offset,int tamanio_de_contenido,void* contenido, op_code COD_OP_LECTURA_O_ESCRITURA);
void confirmar_escritura_correcta(info_server* stick_actual, int confirmacion);
void* leer_uno_o_mas_sticks(t_list* lista_de_sticks, info_server* stick_actual,int direccion_fisica, int tam_a_leer, void* destino_final);
int escribir_uno_o_mas_sticks(t_list* lista_de_sticks, info_server* stick_actual,int direccion_fisica, int tam_a_escribir,void* contenido);
#endif