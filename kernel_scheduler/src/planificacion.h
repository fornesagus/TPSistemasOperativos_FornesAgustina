#ifndef PLANIFICACION_H_
#define PLANIFICACION_H_

#include "kernel_scheduler.h"
#include "syscalls_io.h"

typedef struct {
    t_cpu* cpu;
    int dispatch_id;
} t_quantum_args;
t_quantum_args* t_quantum_args_create (t_cpu*cpu, int dispatch_id);

t_pcb* crear_pcb(char* path, int prioridad);
char* estado_a_string(estadoProceso estado);
void cambiar_estado_pcb(t_pcb* pcb, estadoProceso nuevo_estado);
estadoProceso leer_estado_pcb(t_pcb* pcb);

void avisar_creacion_proceso_a_memoria(t_pcb* pcb);

void* planificador_largo_plazo(void* arg);
void* planificador_corto_plazo(void* arg);
void* reloj_quantum(void *arg);

t_cpu* obtener_cpu_libre(void);
void liberar_cpu(t_cpu* cpu);
void enviar_dispatch_a_cpu(t_cpu* cpu, t_pcb* pcb);
void interrumpir_cpu_por_quantum(t_cpu* cpu, int pid);

void inicializar_colas_ready(const char** algoritmos_cmn);

void push_proceso_cola_ready(t_pcb* pcb);
t_pcb* pop_proceso_de_cola_ready(void);


void register_pcb(t_pcb* pcb);
t_pcb* get_pcb_por_id(int id);
void desbloquear_proceso(t_pcb* pcb);

t_algoritmo_planificacion algoritmo_from_string(const char* str);

#endif