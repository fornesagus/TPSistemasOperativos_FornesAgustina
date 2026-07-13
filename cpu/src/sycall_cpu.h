#ifndef SYCALL_CPU_H
#define SYCALL_CPU_H

#include "cpu.h"
#include "estructuras_cpu.h"

extern bool hubo_syscall;

void fn_SYCALL(t_instruccion* instruccion);

#endif