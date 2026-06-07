#ifndef PLANIFICACION_H
#define PLANIFICACION_H

#include "kernel_scheduler.h"

int generar_pid(void);
t_pcb* crear_pcb(char* path, int prioridad);
char* estado_a_string(estadoProceso estado);
void avisar_creacion_proceso_a_memoria(t_pcb* pcb);
void cambiar_estado(t_pcb* pcb, estadoProceso nuevo_estado);


void* planificador_largo_plazo(void* arg);
void* planificador_corto_plazo(void* arg);
void* reloj_quantum(void* arg);


t_cpu* obtener_cpu_libre();
void liberar_cpu(t_cpu* cpu);
void enviar_dispatch_a_cpu(t_cpu* cpu, t_pcb* pcb);
void interrumpir_cpu_por_quantum(t_cpu* cpu, int pid);


#endif