#ifndef CICLO_DE_INSTRUCCION_H
#define CICLO_DE_INSTRUCCION_H

#include "cpu.h"
#include "estructuras_cpu.h"
#include "instrucciones_cpu.h"
#include "sycall_cpu.h"


void fetch(void);
void decode(void);
void execute(void);
void check_interrupt(void);
#endif