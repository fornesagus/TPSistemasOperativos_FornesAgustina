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

void set_io_libre (t_io_kernel* io);
void set_io_ocupada(t_io_kernel* io, t_pcb* pcb);
void bloqueado_io(t_cpu* cpu);
void finalizar_io(t_io_kernel* io);
t_io_kernel* get_io_libre(tipo_io_KS tipo);
void push_pedido_cola_io (t_pedido_io* pedido_io, tipo_io_KS tipo_io);
t_pedido_io* pop_pedido_cola_io (tipo_io_KS tipo_io);
t_pedido_io* t_pedido_io_create(int pid,int total_a_leer, int dir_fisica, int sleep_ms);

#endif