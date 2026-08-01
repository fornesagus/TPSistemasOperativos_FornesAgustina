#include <stdlib.h>
#include <string.h>
#include "syscalls.h"
#include "kernel_scheduler.h"
#include "planificacion.h"

//Funciones de manejo de syscalls
void manejar_mutex_create(t_cpu* cpu) {
    t_list* valores = recibir_paquete(cpu->socket_dispatch);

    if (list_size(valores) < 1) {
        log_error(logger, "MUTEX_CREATE inválido: falta el nombre del mutex");
        list_destroy_and_destroy_elements(valores, free);
        return;
    }

    t_pcb* pcb = cpu->pcb_ejecutando;

    if (pcb == NULL) {
        log_error(logger, "CPU %d pidió MUTEX_CREATE pero no tenía PCB ejecutando", cpu->id_cpu);
        list_destroy_and_destroy_elements(valores, free);
        return;
    }

    log_info(logger, "## (%d) - Solicitó syscall: MUTEX_CREATE", pcb->pid);

    char* nombre = strdup((char*)list_get(valores, 0));

    bool creado = syscall_mutex_create(cpu, nombre);

    if(creado) {
        resolver_syscall_no_bloqueante(cpu);
    } else {
        interrumpir_cpu(cpu);
    }
    free(nombre);
    list_destroy_and_destroy_elements(valores, free);
}

void manejar_mutex_lock(t_cpu* cpu) {
    t_list* valores = recibir_paquete(cpu->socket_dispatch);

    if (list_size(valores) < 1) {
        log_error(logger, "MUTEX_LOCK inválido: falta el nombre del mutex");
        list_destroy_and_destroy_elements(valores, free);
        return;
    }

    t_pcb* pcb = cpu->pcb_ejecutando;

    if (pcb == NULL) {
        log_error(logger, "CPU %d pidió MUTEX_LOCK pero no tenía PCB ejecutando", cpu->id_cpu);
        list_destroy_and_destroy_elements(valores, free);
        return;
    }

    char* nombre = strdup((char*)list_get(valores, 0));

    log_info(logger, "## (%d) - Solicitó syscall: MUTEX_LOCK: %s", pcb->pid, nombre);

    t_mutex_lock_resultado resultado = syscall_mutex_lock(cpu, nombre);

    if(resultado == MUTEX_LOCK_TOMADO) {
        resolver_syscall_no_bloqueante(cpu);
    } else if (resultado == MUTEX_LOCK_ERROR) {
        interrumpir_cpu(cpu);
    }

    free(nombre);
    list_destroy_and_destroy_elements(valores, free);
}
void manejar_mutex_unlock(t_cpu* cpu) {
    t_list* valores = recibir_paquete(cpu->socket_dispatch);

    if (list_size(valores) < 1) {
        log_error(logger, "MUTEX_UNLOCK inválido: falta el nombre del mutex");
        list_destroy_and_destroy_elements(valores, free);
        return;
    }

    t_pcb* pcb = cpu->pcb_ejecutando;

    if (pcb == NULL) {
        log_error(logger, "CPU %d pidió MUTEX_UNLOCK pero no tenía PCB ejecutando", cpu->id_cpu);
        list_destroy_and_destroy_elements(valores, free);
        return;
    }
    char* nombre = strdup((char*)list_get(valores, 0));
    log_info(logger, "## (%d) - Solicitó syscall: MUTEX_UNLOCK:%s", pcb->pid,nombre);
    bool liberado = syscall_mutex_unlock(cpu, nombre);

    if(liberado) {
        resolver_syscall_no_bloqueante(cpu);
    } else {
        interrumpir_cpu(cpu);
    }
    free(nombre);
    list_destroy_and_destroy_elements(valores, free);
}


void manejar_mem_alloc(t_cpu* cpu) {
    t_list* valores = recibir_paquete(cpu->socket_dispatch);

    if (valores == NULL || list_size(valores) < 2) {
        log_error(logger, "MEM_ALLOC inválido: faltan parámetros");

        if (valores != NULL) {
            list_destroy_and_destroy_elements(valores, free);
        }

        return;
    }

    t_pcb* pcb = cpu->pcb_ejecutando;

    if (pcb == NULL) {
        log_error(logger, "CPU %d pidió MEM_ALLOC pero no tenía PCB ejecutando", cpu->id_cpu);
        list_destroy_and_destroy_elements(valores, free);
        return;
    }

    int id_segmento = *(int*)list_get(valores, 0);
    int size_segmento = *(int*)list_get(valores, 1);
    int pid = pcb->pid;

    log_info(logger, "## (%d) - Solicitó syscall: MEM_ALLOC: ID_SEG:%d, SIZE:%d", pid, id_segmento, size_segmento);

    pcb->cpu_preferida = cpu;

    pthread_mutex_lock(&mutex_lista_cpu);
    cpu->esperando_respuesta_memoria = true;
    pthread_mutex_unlock(&mutex_lista_cpu);

    syscall_mem_alloc(pid, id_segmento, size_segmento);

    list_destroy_and_destroy_elements(valores, free);
}

void manejar_mem_free(t_cpu* cpu) {
    t_list* valores = recibir_paquete(cpu->socket_dispatch);

    if (valores == NULL || list_size(valores) < 1) {
        log_error(logger, "MEM_FREE inválido: faltan parámetros");

        if (valores != NULL) {
            list_destroy_and_destroy_elements(valores, free);
        }

        return;
    }

    t_pcb* pcb = cpu->pcb_ejecutando;

    if (pcb == NULL) {
        log_error(logger, "CPU %d pidió MEM_FREE pero no tenía PCB ejecutando", cpu->id_cpu);
        list_destroy_and_destroy_elements(valores, free);
        return;
    }

    int id_segmento = *(int*)list_get(valores, 0);
    int pid = pcb->pid;

    log_info(logger, "## (%d) - Solicitó syscall: MEM_FREE: ID_SEG:%d", pid, id_segmento);

    pcb->cpu_preferida = cpu;

    pthread_mutex_lock(&mutex_lista_cpu);
    cpu->esperando_respuesta_memoria = true;
    pthread_mutex_unlock(&mutex_lista_cpu);

    syscall_mem_free(pid, id_segmento);

    list_destroy_and_destroy_elements(valores, free);
}

void manejar_sleep(t_cpu* cpu) {
    t_list* valores = recibir_paquete(cpu->socket_dispatch);

    if (list_size(valores) < 1) {
        log_error(logger, "SLEEP inválido: falta el tiempo");
        list_destroy_and_destroy_elements(valores, free);
        return;
    }

    t_pcb* pcb = cpu->pcb_ejecutando;

    if (pcb == NULL) {
        log_error(logger, "CPU %d pidió SLEEP pero no tenía PCB ejecutando", cpu->id_cpu);
        list_destroy_and_destroy_elements(valores, free);
        return;
    }

    int tiempo = *(int*)list_get(valores, 0);

    log_info(logger, "## (%d) - Solicitó syscall: SLEEP: %d ms", pcb->pid,tiempo);

    t_syscall* syscall = syscall_sleep_create(pcb->pid, cpu->id_cpu, tiempo);
    pcb->syscall = syscall;
    push_pedido_cola_io(syscall, IO_SLEEP);

    bloquear_proceso(pcb);
    liberar_cpu(cpu);

    list_destroy_and_destroy_elements(valores, free);
}

void manejar_stdout(t_cpu *cpu) {
    t_list *valores = recibir_paquete(cpu->socket_dispatch);
    if (list_size(valores) < 2) {
        log_error(logger, "STDOUT inválido: faltan parámetros");
        list_destroy_and_destroy_elements(valores, free);
        return;
    }

    t_pcb *pcb = cpu->pcb_ejecutando;
    if (pcb == NULL) {
        log_error(logger, "CPU %d pidió STDOUT pero no tenía PCB ejecutando", cpu->id_cpu);
        return;
    }

    int dir_fisica = *((int *)list_get(valores, 0));
    int tamanio = *((int *)list_get(valores, 1));
    log_info(logger, "## (%d) - Solicitó syscall: STDOUT", pcb->pid);

    t_syscall* syscall = syscall_stdout_create(pcb->pid,cpu->id_cpu,tamanio,dir_fisica);
    pcb->syscall = syscall;

    bloquear_proceso(pcb);
    liberar_cpu(cpu);

    t_paquete* paquete = crear_paquete(OP_KS_KM_MEMORY_READ_REQUEST, crear_buffer()); //Primero Kernel Memory debe leer los bytes y devolverlos al Scheduler; recién ahí se manda el texto a IO
    agregar_a_paquete(paquete, &pcb->pid, sizeof(int));
    agregar_a_paquete(paquete, &dir_fisica, sizeof(int));
    agregar_a_paquete(paquete, &tamanio, sizeof(int));
    enviar_paquete(paquete, conexion_memoria);
    destruir_paquete(paquete);

    list_destroy_and_destroy_elements(valores, free);
}

void manejar_stdin(t_cpu *cpu) {
    t_list *valores = recibir_paquete(cpu->socket_dispatch);
    if (list_size(valores) < 2) {
        log_error(logger, "STDIN inválido: faltan parámetros");
        list_destroy_and_destroy_elements(valores, free);
        return;
    }

    t_pcb *pcb = cpu->pcb_ejecutando;
    if (pcb == NULL) {
        log_error(logger, "CPU %d pidió STDIN pero no tenía PCB ejecutando", cpu->id_cpu);
        return;
    }
    
    int dir_fisica = *((int *)list_get(valores, 0));//base
    int tamanio = *((int *)list_get(valores, 1));
    log_info(logger, "## (%d) - Solicitó syscall: STDIN", pcb->pid);

    t_syscall* syscall = syscall_stdin_create(pcb->pid, cpu->id_cpu, tamanio, dir_fisica);
    pcb->syscall = syscall;

    bloquear_proceso(pcb);
    liberar_cpu(cpu);
    push_pedido_cola_io(syscall, IO_STDIN);

    list_destroy_and_destroy_elements(valores, free);
    return;

}


void manejar_init_proc(t_cpu* cpu) {
    t_list* valores = recibir_paquete(cpu->socket_dispatch);

    if (list_size(valores) < 2) {
        log_error(logger, "INIT_PROC inválido: faltan parámetros");
        list_destroy_and_destroy_elements(valores, free);
        return;
    }

    t_pcb* pcb_actual = cpu->pcb_ejecutando;

    if (pcb_actual == NULL) {
        log_error(logger, "CPU %d pidió INIT_PROC pero no tenía PCB ejecutando", cpu->id_cpu);
        list_destroy_and_destroy_elements(valores, free);
        return;
    }

    char* nombre_archivo = strdup((char*)list_get(valores, 0));
    int prioridad = *(int*)list_get(valores, 1);

    log_info(logger, "## PID: %d - Solicitó syscall: INIT_PROC %s, %d", pcb_actual->pid, nombre_archivo, prioridad);

    syscall_init_proc(cpu, nombre_archivo, prioridad);
    interrumpir_cpu(cpu);

    free(nombre_archivo);
    list_destroy_and_destroy_elements(valores, free);
}


void manejar_exit(t_cpu *cpu) {
    if(cpu == NULL) {
        return;
    }
    pthread_mutex_lock(&mutex_lista_cpu);
    t_pcb *pcb = cpu->pcb_ejecutando;
    pthread_mutex_unlock(&mutex_lista_cpu);

    if (pcb == NULL) {
        log_error(logger, "CPU %d aviso EXIT pero no tenia PCB ejecutando", cpu->id_cpu);
        return;
    }

    log_info(logger, "## PID: %d - Solicitó syscall: EXIT",pcb->pid);
    syscall_exit(cpu);//dentro ya maneja el paso a EXIT

    /*
     EXIT es definitivo.
     Aunque exista un desalojo pendiente,
     el PCB no puede seguir asociado a la CPU.
     */

    liberar_cpu_por_finalizacion(cpu);
}

bool syscall_mutex_create(t_cpu* cpu, char* nombre){
    t_pcb* pcb = cpu->pcb_ejecutando;

    if(pcb == NULL) {
        log_error(logger, "No se pudo crear el mutex %s porque la CPU %d no tiene un PCB ejecutando", nombre, cpu->id_cpu);
        return false;
    }
    pthread_mutex_lock(&mutex_mutexes);
    t_mutex_kernel *existente = buscar_mutex(nombre);

    if (existente != NULL)//intenta crear un mutex con nombre ya existente
    {
        pthread_mutex_unlock(&mutex_mutexes);
        log_error(logger, "PID %d intentó crear mutex [%s] con nombre ya existente",pcb->pid,nombre);
        return false;
    }
    t_mutex_kernel *nuevo = malloc(sizeof(t_mutex_kernel));
    nuevo->nombre = strdup(nombre);
    nuevo->pid_proceso_actual = -1;
    nuevo->cola_bloqueados = queue_create();

    list_add(lista_mutex, nuevo);
    pthread_mutex_unlock(&mutex_mutexes);

    return true;
}

t_mutex_lock_resultado syscall_mutex_lock(t_cpu* cpu, char* nombre) {
    t_pcb* pcb = cpu->pcb_ejecutando;

    if (pcb == NULL) {
        log_error(logger, "CPU %d intentó realizar MUTEX_LOCK sin PCB ejecutando", cpu->id_cpu);
        return MUTEX_LOCK_ERROR;
    }

    pthread_mutex_lock(&mutex_mutexes);

    t_mutex_kernel* mutex = buscar_mutex(nombre);

    if (mutex == NULL) {
        pthread_mutex_unlock(&mutex_mutexes);
        log_error(logger, "PID %d intentó usar mutex %s que no existe", pcb->pid, nombre);
        
        return MUTEX_LOCK_ERROR;
    }

    if (mutex->pid_proceso_actual == -1) {
        mutex->pid_proceso_actual = pcb->pid;
        list_add(pcb->mutex_poseidos, mutex);

        pthread_mutex_unlock(&mutex_mutexes);

        log_info(logger, "## (%d) Toma el Mutex %s", pcb->pid, nombre);

        return MUTEX_LOCK_TOMADO;
    }

    t_pcb* duenio = get_pcb_por_id(mutex->pid_proceso_actual);

    queue_push(mutex->cola_bloqueados, pcb);

    if (duenio != NULL) recalcular_prioridad(duenio);

    bloquear_proceso(pcb);

    pthread_mutex_unlock(&mutex_mutexes);

    liberar_cpu(cpu);

    return MUTEX_LOCK_BLOQUEADO;
}

bool syscall_mutex_unlock(t_cpu* cpu, char* nombre) {
    t_pcb* pcb = cpu->pcb_ejecutando;
    t_pcb* desbloqueado = NULL;
    
    if (pcb == NULL) {
        log_error(logger, "CPU %d intentó realizar MUTEX_UNLOCK sin PCB ejecutando", cpu->id_cpu);
        return false;
    }

    pthread_mutex_lock(&mutex_mutexes);

    t_mutex_kernel* mutex = buscar_mutex(nombre);

    if (mutex == NULL) {
        pthread_mutex_unlock(&mutex_mutexes);
        log_error(logger, "PID %d intentó usar mutex %s que no existe", pcb->pid, nombre);
        return false;
    }

    if (mutex->pid_proceso_actual != pcb->pid) {
        pthread_mutex_unlock(&mutex_mutexes);
        log_error(logger, "PID %d intentó liberar mutex %s que no posee", pcb->pid, nombre);
        return false;
    }

    log_info(logger, "## (%d) Libera el Mutex %s", pcb->pid, nombre);

    list_remove_element(pcb->mutex_poseidos, mutex);

    if (queue_is_empty(mutex->cola_bloqueados)) {
        mutex->pid_proceso_actual = -1;
        recalcular_prioridad(pcb);
        pthread_mutex_unlock(&mutex_mutexes);
        return true;
    }

    desbloqueado = queue_pop(mutex->cola_bloqueados);
    mutex->pid_proceso_actual = desbloqueado->pid;

    list_add(desbloqueado->mutex_poseidos, mutex);

    recalcular_prioridad(pcb);
    recalcular_prioridad(desbloqueado);

    pthread_mutex_unlock(&mutex_mutexes);

    desbloquear_proceso(desbloqueado);

    log_info(logger, "## (%d) Toma el Mutex %s", desbloqueado->pid, nombre);

    return true;
}

void syscall_mem_alloc(int pid, int id_segmento, int size_segmento) {
    t_paquete* paquete = crear_paquete(OP_KS_KM_CREATE_SEGMENT_REQUEST, crear_buffer());
    agregar_a_paquete(paquete, &pid, sizeof(int));
    agregar_a_paquete(paquete, &id_segmento, sizeof(int));
    agregar_a_paquete(paquete, &size_segmento, sizeof(int));
    enviar_paquete(paquete, conexion_memoria);
    destruir_paquete(paquete);
}

void syscall_mem_free(int pid, int id_segmento) {
    t_paquete* paquete = crear_paquete(OP_KS_KM_FREE_SEGMENT_REQUEST, crear_buffer());
    agregar_a_paquete(paquete, &pid, sizeof(int));
    agregar_a_paquete(paquete, &id_segmento, sizeof(int));
    enviar_paquete(paquete, conexion_memoria);
    destruir_paquete(paquete);
}


void syscall_init_proc(t_cpu* cpu, char* nombre_archivo, int prioridad){
    t_pcb *nuevo_pcb = crear_pcb(nombre_archivo, prioridad);
    register_pcb(nuevo_pcb);
    //log_obligatorio_3
    log_info(logger, "## PID: %d - Se crea el proceso - Estado: NEW", nuevo_pcb->pid);

    pthread_mutex_lock(&mutex_new);
    queue_push(cola_new, nuevo_pcb);
    pthread_mutex_unlock(&mutex_new);
    
    avisar_creacion_proceso_a_memoria(nuevo_pcb);
}

void syscall_exit(t_cpu* cpu) {
    t_pcb* pcb = cpu->pcb_ejecutando;

    if (pcb == NULL) {
        return;
    }
    int pid = pcb->pid;

    log_info(logger, "## (%d) finalizó su ejecución con motivo de SUCCESS", pid);
    terminar_proceso(pcb, "SUCCESS");
}

// Helpers para crear syscalls con los argumentos ya en la lista
t_syscall* syscall_sleep_create(int pid, int id_origin_cpu, int sleep_ms){
    t_syscall* syscall= malloc(sizeof(t_syscall));
    syscall->pid=pid;
    syscall->cpu_id=id_origin_cpu;
    syscall->tipo=SYSCALL_SLEEP;
    syscall->args_io_sleep.sleep_ms=sleep_ms;
    return syscall;
}

t_syscall* syscall_stdin_create(int pid, int id_origin_cpu, int size, int dir_fisica){
    t_syscall* syscall= malloc(sizeof(t_syscall));
    syscall->pid=pid;
    syscall->cpu_id=id_origin_cpu;
    syscall->tipo=SYSCALL_STDIN;
    syscall->args_io_stdin.dir_fisica=dir_fisica;
    syscall->args_io_stdin.size_a_leer=size;
    return syscall;
}

t_syscall* syscall_stdout_create(int pid, int id_origin_cpu, int size, int dir_fisica){
    t_syscall* syscall= malloc(sizeof(t_syscall));
    syscall->pid=pid;
    syscall->cpu_id=id_origin_cpu;
    syscall->tipo=SYSCALL_STDOUT;
    syscall->args_io_stdout.dir_fisica=dir_fisica;
    syscall->args_io_stdout.size_a_leer=size;
    syscall->args_io_stdout.datos_a_mostrar=NULL;
    return syscall;
}

void t_syscall_destroy(t_syscall* syscall) {
    if (syscall == NULL)
        return;

    switch (syscall->tipo) {

    case SYSCALL_SLEEP:
        break;

    case SYSCALL_STDIN:
        /* liberar futuros punteros */
        break;

    case SYSCALL_STDOUT:
        free(syscall->args_io_stdout.datos_a_mostrar);
        break;

    default:
        break;
    }

    free(syscall);
}
