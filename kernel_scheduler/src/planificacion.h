#ifndef PLANIFICACION_H_
#define PLANIFICACION_H_

#include "kernel_scheduler.h"
#include "syscalls.h"

typedef struct {
    t_cpu* cpu;
    int dispatch_id;
} t_quantum_args;

t_quantum_args* t_quantum_args_create (t_cpu* cpu, int dispatch_id);
//Funciones Proceso
t_pcb* crear_pcb(char* path, int prioridad);
char* estado_a_string(estadoProceso estado);
void cambiar_estado_pcb(t_pcb* pcb, estadoProceso nuevo_estado);
estadoProceso leer_estado_pcb(t_pcb* pcb);
void register_pcb(t_pcb* pcb);
t_pcb* get_pcb_por_id(int id);
void bloquear_proceso(t_pcb* pcb);
void desbloquear_proceso(t_pcb* pcb);
void avisar_creacion_proceso_a_memoria(t_pcb* pcb);

//Funciones Planificadores
void* planificador_largo_plazo(void* arg);
void *planificador_mediano_plazo(void *arg);
void* planificador_corto_plazo(void* arg);
void* reloj_quantum(void *arg);

t_st_scheduler_request* t_st_scheduler_request_create(code_st_scheduler code, void* arg );
t_st_scheduler_request* pop_cola_st_scheduler();
void push_cola_st_scheduler(t_st_scheduler_request* request);

//Funciones CPU
t_cpu* obtener_cpu_libre(void);
void liberar_cpu(t_cpu* cpu);
void enviar_dispatch_a_cpu(t_cpu* cpu, t_pcb* pcb);
void interrumpir_cpu_por_quantum(t_cpu* cpu, int pid);

//Funciones Colas Ready
void inicializar_colas_ready(char** algoritmos_cmn);
void push_cola_ready(t_pcb* pcb);
t_pcb* pop_proceso_de_cola_ready(void);


//Funciones  IO
void set_io_libre (t_io_kernel* io);
void push_pedido_cola_io (void* pedido_io, tipo_io_KS tipo_io);
void* pop_pedido_cola_io (tipo_io_KS tipo_io);
t_io_kernel* get_io_libre(tipo_io_KS tipo);

void* atender_pedidos_io_sleep (void* args);
void* atender_pedidos_io_stdin (void* args);
void* atender_pedidos_io_stdout (void* args);

t_algoritmo_planificacion algoritmo_from_string(const char* str);

#endif