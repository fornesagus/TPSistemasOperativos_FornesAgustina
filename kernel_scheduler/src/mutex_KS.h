#ifndef MUTEX_KS_H
#define MUTEX_KS_H

#include "kernel_scheduler.h"

void manejar_mutex_create(t_cpu* cpu);
void manejar_mutex_lock(t_cpu* cpu);
void manejar_mutex_unlock(t_cpu* cpu);

t_mutex_kernel* buscar_mutex(char* nombre);

#endif
