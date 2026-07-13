#ifndef INSTRUCCIONES_CPU_H
#define INSTRUCCIONES_CPU_H

#include "cpu.h"
#include "estructuras_cpu.h"
extern bool pc_se_a_modificado_por_instruccion_jnz;

void fn_instruccion_NOOP(t_instruccion* instruccion);
void fn_instruccion_SET(t_instruccion* instruccion);
void fn_instruccion_SUM(t_instruccion* instruccion);
void fn_instruccion_SUB(t_instruccion* instruccion);
void fn_instruccion_JNZ(t_instruccion* instruccion);
void fn_instruccion_COPY_MEM(t_instruccion* instruccion);
void fn_instruccion_MOVE_IN(t_instruccion* instruccion);
void fn_instruccion_MOVE_OUT(t_instruccion* instruccion);

#endif