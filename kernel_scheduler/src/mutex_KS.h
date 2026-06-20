#ifndef MUTEX_KS_H
#define MUTEX_KS_H
#include <commons/collections/queue.h>
typedef struct t_mutex_kernel {
    char* nombre;
    int pid_proceso_actual;
    t_queue* cola_bloqueados;
} t_mutex_kernel;

t_mutex_kernel* buscar_mutex(char* nombre);

#endif
