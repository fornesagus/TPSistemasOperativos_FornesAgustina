#ifndef SYSCALLS_IO_H
#define SYSCALLS_IO_H

#include "kernel_scheduler.h"
#include "planificacion.h"

typedef enum {
    SYSCALL_MUTEX_LOCK, 
    SYSCALL_MUTEX_UNLOCK, 
    SYSCALL_MEM_ALLOC, 
    SYSCALL_MEM_FREE, 
    SYSCALL_SLEEP,
    SYSCALL_STDOUT,
    SYSCALL_STDIN,
    SYSCALL_INIT_PROC, 
    SYSCALL_EXIT,
}t_syscall_code;
typedef struct 
{
    t_syscall_code syscall_code;
    int id_origin_cpu;
    void* syscall_args;
}t_syscall;
typedef struct
{
    int pid;
    int sleep_ms;
}t_syscall_io_sleep;

typedef struct
{
    int pid;
    int size_a_leer;
    int dir_fisica;
}t_syscall_io_stdin;

typedef struct
{
    int pid;
    int size_a_leer;
    int dir_fisica;
    char* texto_io;
}t_syscall_io_stdout;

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
void push_pedido_cola_io (void* pedido_io, tipo_io_KS tipo_io);
void* pop_pedido_cola_io (tipo_io_KS tipo_io);
void* peak_pedido_cola_io (tipo_io_KS tipo_io);

void push_cola_pedidos_syscalls(t_syscall* syscall);
t_syscall* pop_cola_pedidos_syscalls();
void t_syscall_destroy(t_syscall* syscall);
t_syscall* t_sycall_create(t_syscall_code syscall_code,int id_origin_cpu,void* syscall_args);
t_syscall_io_sleep* t_syscall_io_sleep_create(int pid, int sleep_ms);
t_syscall_io_stdin* t_syscall_io_stdin_create(int pid, int size, int dir_fisica);
t_syscall_io_stdout* t_syscall_io_stdout_create(int pid, int size, int dir_fisica);
void t_pedido_io_destroy(void* pedido_io);

#endif