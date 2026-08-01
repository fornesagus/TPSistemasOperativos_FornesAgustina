#ifndef PLANIFICACION_H_
#define PLANIFICACION_H_
#include <errno.h>
#include "protocolo.h"
#include "kernel_scheduler.h"
#include "syscalls.h"
#include "procesos.h"


t_quantum_args* t_quantum_args_create (t_cpu* cpu, int dispatch_id);
void blue_screen();
//Funciones Planificadores
void* planificador_largo_plazo(void* arg);
void *planificador_mediano_plazo(void *arg);
void* planificador_corto_plazo(void* arg);
void* reloj_quantum(void *arg);

void solicitar_desuspension_a_km();
void manejar_compactacion ();

//Funciones CPU
t_cpu* obtener_cpu_libre(t_cpu* cpu_preferida);
void liberar_cpu(t_cpu* cpu);
void liberar_cpu_por_finalizacion(t_cpu* cpu);
void bloquear_cpu(t_cpu* cpu);
void interrumpir_cpu(t_cpu* cpu);
void enviar_dispatch_a_cpu(t_cpu* cpu, t_pcb* pcb);
void resolver_syscall_no_bloqueante(t_cpu* cpu);
void interrumpir_cpu_por_quantum(t_cpu* cpu, int pid);
t_cpu* get_cpu_por_pid(int pid);


void avisar_creacion_proceso_a_memoria(t_pcb *pcb);
//Funciones Colas Ready
void inicializar_colas_ready(char** algoritmos_cmn);
void push_cola_ready(t_pcb* pcb);
void push_cola_ready_al_inicio(t_pcb* pcb);

t_pcb* pop_cola_ready(void);
t_pcb* peak_cola_ready(void) ;
t_pcb* get_best_ready(void);
t_cpu* get_cpu_with_worst_exec(void);
bool remove_cola_ready(t_pcb* pcb);

//Funciones  IO
void set_io_libre (t_io_kernel* io);
void push_pedido_cola_io (void* pedido_io, tipo_io_KS tipo_io);
void* pop_pedido_cola_io (tipo_io_KS tipo_io);
t_io_kernel* get_io_libre(tipo_io_KS tipo);

void* atender_pedidos_io_sleep (void* args);
void* atender_pedidos_io_stdin (void* args);
void* atender_pedidos_io_stdout (void* args);

t_algoritmo_planificacion string_a_algoritmo(const char* str);
char* algoritmo_a_string(t_algoritmo_planificacion algoritmo) ;
bool comparador_prioridad_time_susp(void* a, void* b);

#endif