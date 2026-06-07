#ifndef SYSCALLS_IO_H
#define SYSCALLS_IO_H

#include "kernel_scheduler.h"


void manejar_sleep(t_cpu* cpu);
void manejar_stdin(t_cpu* cpu);
void manejar_stdout(t_cpu* cpu);
void manejar_exit(t_cpu* cpu);
void manejar_quantum_completo(t_cpu* cpu);
void manejar_io_desde_cpu(t_cpu* cpu);
void manejar_init_proc(t_cpu* cpu);

void bloqueado_io(t_cpu* cpu);
void finalizar_io(t_io_kernel* io);
t_io_kernel* io_libre(tipo_io_KS tipo);

#endif