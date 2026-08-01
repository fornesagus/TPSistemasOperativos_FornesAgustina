#ifndef SYSCALLS_H
#define SYSCALLS_H

#include <commons/collections/list.h>
#include "procesos.h"

typedef enum {
    MUTEX_LOCK_TOMADO,
    MUTEX_LOCK_BLOQUEADO,
    MUTEX_LOCK_ERROR
} t_mutex_lock_resultado;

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
    t_syscall_code tipo;
    int pid;
    int cpu_id;
    union {
        struct {
            int sleep_ms;
        }args_io_sleep;

        struct {
            int size_a_leer;
            int dir_fisica;
        }args_io_stdin;

        struct {
            int size_a_leer;
            int dir_fisica;
            char* datos_a_mostrar;
        }args_io_stdout;
    };
} t_syscall;
//Funciones de manejo de syscalls. No las atienden, solo generan el pedido de syscall.
void manejar_mutex_create(t_cpu* cpu);
void manejar_mutex_lock(t_cpu* cpu);
void manejar_mutex_unlock(t_cpu* cpu);
void manejar_mem_alloc(t_cpu* cpu);
void manejar_mem_free(t_cpu* cpu);
void manejar_sleep( t_cpu* cpu);
void manejar_stdout(t_cpu* cpu);
void manejar_stdin(t_cpu* cpu);
void manejar_exit(t_cpu* cpu);
void manejar_init_proc(t_cpu* cpu);

void manejar_quantum_completo(t_cpu* cpu);
//Funciones relacionadas a IO

//Funciones relacionadas a Syscalls.

void t_syscall_destroy(t_syscall* syscall);


bool syscall_mutex_create(t_cpu* cpu, char* nombre);
t_mutex_lock_resultado syscall_mutex_lock(t_cpu* cpu, char* nombre);
bool syscall_mutex_unlock(t_cpu* cpu, char* nombre);
void syscall_mem_alloc(int pid, int id_segmento, int size_segmento);
void syscall_mem_free(int pid, int id_segmento);
void syscall_init_proc(t_cpu* cpu, char* path, int prioridad);
void syscall_exit(t_cpu* cpu);


// Helpers para crear syscalls con los argumentos ya en la lista
t_syscall* syscall_sleep_create(int pid, int id_origin_cpu, int sleep_ms);
t_syscall* syscall_stdin_create(int pid, int id_origin_cpu, int size, int dir_fisica);
t_syscall* syscall_stdout_create(int pid, int id_origin_cpu, int size, int dir_fisica);





#endif