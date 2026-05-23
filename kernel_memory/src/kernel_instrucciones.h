#ifndef KERNEL_INSTRUCCIONES_H
#define KERNEL_INSTRUCCIONES_H
#include "kernel_memory.h"

void agregar_instrucciones_a_diccionario(int pid, char* path, t_log* logger);

char* obtener_instruccion(int pid, int pc, t_log* logger);

#endif