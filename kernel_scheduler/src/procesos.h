#ifndef PROCESOS_H
#define PROCESOS_H

#include "protocolo.h"
#include "planificacion.h"
#include <commons/collections/list.h>

typedef enum {
    NEW,
    READY,
    EXEC,
    BLOCK,
    SUSP_READY,
    SUSP_BLOCK,
    EXIT
} estadoProceso;

typedef struct t_pcb {
    int pid;
    int pc;
    int prioridad_original;
    int prioridad_actual;
    estadoProceso estado;
    char* path;
    t_list* mutex_poseidos;
    struct timespec blocked_since;
    struct timespec suspended_since;
    void* syscall; 
} t_pcb;

//Funciones Proceso
t_pcb* crear_pcb(char* path, int prioridad);
void register_pcb(t_pcb* pcb);
t_pcb* get_pcb_por_id(int id);

/* Cambios de estado */
void cambiar_estado_pcb(t_pcb* pcb, estadoProceso nuevo_estado);
estadoProceso leer_estado_pcb(t_pcb* pcb);
char* estado_a_string(estadoProceso estado);

/* Transiciones de estado de proceso */
void bloquear_proceso(t_pcb* pcb);
void desbloquear_proceso(t_pcb* pcb);
void interrumpir_proceso(t_pcb* pcb);
void suspender_proceso(t_pcb* pcb);
void desuspender_proceso(t_pcb* pcb);
void desalojar_proceso(t_pcb* best_pcb, t_pcb* worst_pcb);

/* Gestión de procesos suspendidos */
void add_proceso_a_suspendidos(t_pcb* pcb);


/* Utilidades de tiempo */
uint64_t tiempo_bloqueado_proceso(t_pcb* pcb);
uint64_t timespec_to_ms(struct timespec ts);
uint64_t current_time_ms(void);
struct timespec current_time(void);

#endif // PROCESOS_H