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

    char* nombre = strdup((char*)list_get(valores, 0));

    syscall_mutex_create(cpu, nombre);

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

    syscall_mutex_lock(cpu, nombre);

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

    syscall_mutex_unlock(cpu, nombre);

    free(nombre);
    list_destroy_and_destroy_elements(valores, free);
}


void manejar_mem_alloc(t_cpu* cpu){
    t_pcb *pcb_actual = cpu->pcb_ejecutando;
    if (pcb_actual == NULL) {
        log_error(logger, "CPU %d envió INIT_PROC pero no tiene PCB ejecutando", cpu->id_cpu);
        return;
    }
    t_list *valores = recibir_paquete(cpu->socket_dispatch);

    if (list_size(valores) < 2) {
        log_error(logger, "INIT_PROC inválido: faltan parámetros");
        list_destroy_and_destroy_elements(valores, free);
        return;
    }

    int id_segmento = *(int *)list_get(valores, 0);
    int size_segmento= *((int *)list_get(valores, 1));

    syscall_mem_alloc(cpu,id_segmento,size_segmento);

    list_destroy_and_destroy_elements(valores, free);
}void manejar_mem_alloc(t_cpu* cpu) {
    t_list* valores = recibir_paquete(cpu->socket_dispatch);

    if (list_size(valores) < 2) {
        log_error(logger, "MEM_ALLOC inválido: faltan parámetros");
        list_destroy_and_destroy_elements(valores, free);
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

    syscall_mem_alloc(cpu, id_segmento, size_segmento);

    list_destroy_and_destroy_elements(valores, free);
}

void manejar_mem_free(t_cpu* cpu){
    t_pcb *pcb_actual = cpu->pcb_ejecutando;
    if (pcb_actual == NULL) {
        log_error(logger, "CPU %d envió INIT_PROC pero no tiene PCB ejecutando", cpu->id_cpu);
        return;
    }
    t_list *valores = recibir_paquete(cpu->socket_dispatch);

    if (list_size(valores) < 1) {
        log_error(logger, "INIT_PROC inválido: faltan parámetros");
        list_destroy_and_destroy_elements(valores, free);
        return;
    }

    int id_segmento = *(int *)list_get(valores, 0);

    syscall_mem_free(cpu,id_segmento);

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

    log_info(logger, "## (%d) - Solicitó syscall: SLEEP", pcb->pid);

    t_syscall* syscall = syscall_sleep_create(pcb->pid, cpu->id_cpu, tiempo);
    pcb->syscall = syscall;

    push_pedido_cola_io(syscall, IO_SLEEP);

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
    push_pedido_cola_io(syscall,IO_STDOUT);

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

    log_info(logger, "## PID:<%d> - Solicitó syscall: INIT_PROC <%s,%d>", pcb_actual->pid, nombre_archivo, prioridad);

    syscall_init_proc(cpu, nombre_archivo, prioridad);

    free(nombre_archivo);
    list_destroy_and_destroy_elements(valores, free);
}


void manejar_exit(t_cpu *cpu) {
    t_pcb *pcb = cpu->pcb_ejecutando;
    if (pcb == NULL) {
        log_error(logger, "CPU %d aviso EXIT pero no tenia PCB ejecutando", cpu->id_cpu);
        return;
    }

    syscall_exit(cpu);
    
}

void syscall_mutex_create(t_cpu* cpu, char* nombre){
    t_pcb* pcb = cpu->pcb_ejecutando;

    pthread_mutex_lock(&mutex_mutexes);
    t_mutex_kernel *existente = buscar_mutex(nombre);
    if (existente != NULL)//intenta crear un mutex con nombre ya existente
    {
        pthread_mutex_unlock(&mutex_mutexes);
        log_error(logger, "PID %d intentó crear mutex [%s] con nombre ya existente",pcb->pid,nombre);
        return;
    }
    t_mutex_kernel *nuevo = malloc(sizeof(t_mutex_kernel));
    nuevo->nombre = strdup(nombre);
    nuevo->pid_proceso_actual = -1;
    nuevo->cola_bloqueados = queue_create();
    //crear constructor?
    list_add(lista_mutex, nuevo);
    pthread_mutex_unlock(&mutex_mutexes);
    log_info(logger, "## (%d) - Solicitó syscall: MUTEX_CREATE", pcb->pid);
    //interrumpir_cpu(cpu);
}

void syscall_mutex_lock(t_cpu* cpu, char* nombre){
    t_pcb* pcb = cpu->pcb_ejecutando;

    pthread_mutex_lock(&mutex_mutexes);
    t_mutex_kernel* mutex = buscar_mutex(nombre);
    if (mutex == NULL){
        pthread_mutex_unlock(&mutex_mutexes);
        log_error(logger, "PID %d intentó usar mutex %s que no existe",pcb->pid, nombre);
        return;
    }
    if (mutex->pid_proceso_actual == -1){//->El mutex/recurso no esta ocupado. Lo tomamos y pasamos proceso a READY
        mutex->pid_proceso_actual = pcb->pid; 
        pthread_mutex_unlock(&mutex_mutexes);
        list_add( pcb->mutex_poseidos,mutex);
        interrumpir_cpu(cpu);
        log_info(logger, "## (%d) Toma el Mutex <%s>",pcb->pid, nombre);
        return;

    }
    log_info(logger, "## (%d) -Pidio: MUTEX_LOCK pero esta ocupado -> BLOCK", pcb->pid);

    //interrumpir_cpu(cpu);
    recalcular_prioridad(get_pcb_por_id(mutex->pid_proceso_actual));
    pthread_mutex_unlock(&mutex_mutexes);

}

void syscall_mutex_unlock(t_cpu* cpu, char* nombre){
    t_pcb* pcb = cpu->pcb_ejecutando;

    pthread_mutex_lock(&mutex_mutexes);
    t_mutex_kernel *mutex = buscar_mutex(nombre);
    if (mutex == NULL){
        pthread_mutex_unlock(&mutex_mutexes);
        log_error(logger, "PID %d intentó usar mutex %s que no existe",pcb->pid, nombre);
        
        return;
    }
    if (mutex->pid_proceso_actual != pcb->pid){//-> proceso intento liberar mutex que no posee.
        pthread_mutex_unlock(&mutex_mutexes);
        log_error(logger, "PID %d intentó liberar mutex %s que no posee", pcb->pid, nombre);
    
        return;
    }
    //-> libera el mutex y miramos si hay procesos en cola.
    log_info(logger, "## (%d) Libera el Mutex %s", pcb->pid,nombre);
    //interrumpir_cpu(cpu);//pasa a ready
    if (queue_is_empty(mutex->cola_bloqueados))
    {
        mutex->pid_proceso_actual = -1;
        //recalcular_prioridad(pcb); hace falta? si esta vacia significa que no bloquea ningun recurso.
        pthread_mutex_unlock(&mutex_mutexes);
        return;
    }
    else //-> hay procesos en cola
    {
        t_pcb* desbloqueado = queue_pop(mutex->cola_bloqueados);
        mutex->pid_proceso_actual = desbloqueado->pid;
        list_remove_element(pcb->mutex_poseidos,mutex);

        recalcular_prioridad(pcb);

        desbloquear_proceso(desbloqueado);

        log_info(logger, "## (%d) Toma el Mutex %s", desbloqueado->pid, nombre);
    }

    pthread_mutex_unlock(&mutex_mutexes);
}

void syscall_mem_alloc(t_cpu* cpu,int id_segmento, int size_segmento){
    t_pcb* pcb = cpu->pcb_ejecutando;
    t_paquete* paquete= crear_paquete(OP_KS_KM_CREATE_SEGMENT_REQUEST,crear_buffer());
    agregar_a_paquete(paquete, &(pcb->pid), sizeof(int));
    agregar_a_paquete(paquete, &id_segmento, sizeof(int));   
    agregar_a_paquete(paquete, &size_segmento, sizeof(int));   
    enviar_paquete(paquete, conexion_memoria);
    destruir_paquete(paquete);

    //interrumpir_cpu(cpu);
}

void syscall_mem_free(t_cpu* cpu, int id_segmento) {
    t_pcb* pcb = cpu->pcb_ejecutando;
    t_paquete* paquete = crear_paquete(OP_KS_KM_FREE_SEGMENT_REQUEST, crear_buffer());
    agregar_a_paquete(paquete, &(pcb->pid), sizeof(int));
    agregar_a_paquete(paquete, &id_segmento, sizeof(int));
    enviar_paquete(paquete, conexion_memoria);
    destruir_paquete(paquete);
}


void syscall_init_proc(t_cpu* cpu, char* nombre_archivo, int prioridad){
    t_pcb *nuevo_pcb = crear_pcb(nombre_archivo, prioridad);
    register_pcb(nuevo_pcb);
    //log_obligatorio_3
    log_info(logger, "## PID:<%d> - Se crea el proceso - Estado: NEW", nuevo_pcb->pid);
    avisar_creacion_proceso_a_memoria(nuevo_pcb);

    pthread_mutex_lock(&mutex_new);
    queue_push(cola_new, nuevo_pcb);
    pthread_mutex_unlock(&mutex_new);

    // interrumpir_cpu(cpu);
    sem_post(&sem_procesos_new);
}

void syscall_exit(t_cpu* cpu){
    t_pcb* pcb = cpu->pcb_ejecutando;
    if (pcb != NULL) {
        cambiar_estado_pcb(pcb, EXIT);
        pthread_mutex_lock(&mutex_exit);
        queue_push(cola_exit, pcb);
        pthread_mutex_unlock(&mutex_exit);
        log_info(logger, "## (%d) finalizó su ejecución con motivo de SUCCESS", pcb->pid);//revisar
    }
}

// Helpers para crear syscalls con los argumentos ya en la lista
t_syscall* syscall_sleep_create(int pid, int id_origin_cpu, int sleep_ms){
    t_syscall_sleep_args* args= malloc(sizeof(t_syscall_sleep_args));
    args->pid=pid;
    args->id_origin_cpu=id_origin_cpu;
    args->sleep_ms=sleep_ms;

    t_syscall* syscall=malloc(sizeof(t_syscall));
    syscall->syscall_code=SYSCALL_SLEEP;
    syscall->syscall_args=args;
    return syscall;
}

t_syscall* syscall_stdin_create(int pid, int id_origin_cpu, int size, int dir_fisica){
    t_syscall_stdin_args* args= malloc(sizeof(t_syscall_stdin_args));
    args->pid=pid;
    args->id_origin_cpu=id_origin_cpu;
    args->size=size;
    args->dir_fisica=dir_fisica;

    t_syscall* syscall=malloc(sizeof(t_syscall));
    syscall->syscall_code=SYSCALL_STDIN;
    syscall->syscall_args=args;
    return syscall;
}

t_syscall* syscall_stdout_create(int pid, int id_origin_cpu, int size, int dir_fisica){
    t_syscall_stdout_args* args= malloc(sizeof(t_syscall_stdout_args));
    args->pid=pid;
    args->id_origin_cpu=id_origin_cpu;
    args->size=size;
    args->dir_fisica=dir_fisica;
    args->texto_a_mostrar=NULL;

    t_syscall* syscall=malloc(sizeof(t_syscall));
    syscall->syscall_code=SYSCALL_STDOUT;
    syscall->syscall_args=args;
    return syscall;
}

void t_syscall_destroy(t_syscall* syscall){
    if (syscall == NULL) {
        return;
    }
    if (syscall->syscall_args != NULL) {
        list_destroy_and_destroy_elements(syscall->syscall_args, free);
    }
    free(syscall);
}

