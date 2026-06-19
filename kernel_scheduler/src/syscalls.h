#ifndef SYSCALLS_H
#define SYSCALLS_H

#include <commons/collections/list.h>
#include "kernel_scheduler.h"



//Funciones de manejo de syscalls. No las atienden, solo generan el pedido de syscall.
void manejar_sleep( t_cpu* cpu);
void manejar_stdin(t_cpu* cpu);
void manejar_stdout(t_cpu* cpu);
void manejar_exit(t_cpu* cpu);
void manejar_quantum_completo(t_cpu* cpu);
void manejar_io_desde_cpu(t_cpu* cpu);
void manejar_init_proc(t_cpu* cpu);

//Funciones relacionadas a IO


typedef enum {
    SYSCALL_MUTEX_CREATE,
    SYSCALL_MUTEX_LOCK,
    SYSCALL_MUTEX_UNLOCK,
    SYSCALL_MEM_ALLOC,
    SYSCALL_MEM_FREE,
    SYSCALL_SLEEP,
    SYSCALL_STDOUT,
    SYSCALL_STDIN,
    SYSCALL_INIT_PROC,
    SYSCALL_EXIT,
} t_syscall_code;

typedef struct {
    t_syscall_code syscall_code;
    void* syscall_args; // dentro tiene un t_syscall_tipo
} t_syscall;

//Funciones relacionadas a Syscalls.

void* atender_syscalls(void* args);
t_syscall* t_syscall_create(t_syscall_code syscall_code, int pid, int id_origin_cpu, t_list* syscall_args);
void push_cola_pedidos_syscalls(t_syscall* syscall);
t_syscall* pop_cola_pedidos_syscalls();
void t_syscall_destroy(t_syscall* syscall);

// Helpers para crear syscalls con los argumentos ya en la lista
t_syscall* syscall_sleep_create(int pid, int id_origin_cpu, int sleep_ms);
t_syscall* syscall_stdin_create(int pid, int id_origin_cpu, int size, int dir_fisica);
t_syscall* syscall_stdout_create(int pid, int id_origin_cpu, int size, int dir_fisica);
t_syscall* syscall_init_proc_create(int pid, int id_origin_cpu, const char* path, int prioridad);
t_syscall* syscall_exit_create(int pid, int id_origin_cpu);
t_syscall* syscall_mutex_create(int pid, int id_origin_cpu, t_syscall_code tipo_syscall, const char* nombre);
t_syscall* syscall_mem_alloc_create(int pid, int id_origin_cpu, int id_segmento, int size_segmento);
t_syscall* syscall_mem_free_create(int pid, int id_origin_cpu, int id_segmento);


typedef struct {
    int pid;
    int id_origin_cpu;

    char* nombre;

}t_syscall_mutex_args;

typedef struct 
{
    int pid;
    int id_origin_cpu;

    int sleep_ms;
} t_syscall_sleep_args;
typedef struct 
{
    int pid;
    int id_origin_cpu;

    int size;
    int dir_fisica;

    char* texto_a_mostrar;
} t_syscall_stdout_args;
typedef struct 
{
    int pid;
    int id_origin_cpu;

    int size;
    int dir_fisica;
} t_syscall_stdin_args;

typedef struct 
{
    int pid;
    int id_origin_cpu;

    int prioridad;
    char* path;
} t_syscall_init_proc_args;

typedef struct 
{
    int pid;
    int id_origin_cpu;

    int id_segmento;
    int size_segmento;
} t_syscall_mem_alloc_args;

typedef struct 
{
    int pid;
    int id_origin_cpu;

    int id_segmento;
} t_syscall_mem_free_args;

#endif