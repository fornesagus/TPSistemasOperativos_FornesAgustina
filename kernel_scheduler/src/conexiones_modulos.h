#ifndef CONEXIONES_H
#define CONEXIONES_H

#include "kernel_scheduler.h"  

void* atender_cpu(void* arg);
void* atender_io(void* arg);
void* atender_kernel_memory (void* arg);

tipo_io_KS tipo_io_desde_string(char* tipo);


#endif