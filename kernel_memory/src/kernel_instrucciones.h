#ifndef KERNEL_INSTRUCCIONES_H
#define KERNEL_INSTRUCCIONES_H
#include "kernel_memory.h"


char* obtener_instruccion(int pid, int pc, t_log* logger);

#endif