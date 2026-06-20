#include "syscalls.h"

//Funciones de manejo de syscalls. No las atienden, solo generan el pedido de syscall.

void manejar_init_proc(t_cpu *cpu) {
    t_pcb *pcb_actual = cpu->pcb_ejecutando;
    if (pcb_actual == NULL) {
        log_error(logger, "CPU %d envió INIT_PROC pero no tiene PCB ejecutando", cpu->id_cpu);
        return;
    }
    // El paquete que manda CPU debería tener: [path_nuevo_proceso, prioridad]
    t_list *valores = recibir_paquete(cpu->socket_dispatch);

    if (list_size(valores) < 2) {
        log_error(logger, "INIT_PROC inválido: faltan parámetros");
        list_destroy_and_destroy_elements(valores, free);
        return;
    }

    char *path_nuevo = strdup((char *)list_get(valores, 0));
    int prioridad = *((int *)list_get(valores, 1));

    log_info(logger, "## (%d) - Solicitó syscall: INIT_PROC", pcb_actual->pid);
    bloquear_proceso(pcb_actual);
    liberar_cpu(cpu);

    t_syscall* syscall = syscall_init_proc_create(pcb_actual->pid, cpu->id_cpu, path_nuevo, prioridad);
    push_cola_pedidos_syscalls(syscall);
    free(path_nuevo);
    list_destroy_and_destroy_elements(valores, free);
}

void manejar_exit(t_cpu *cpu) {
    t_pcb *pcb = cpu->pcb_ejecutando;

    t_list *valores = recibir_paquete(cpu->socket_dispatch);
    list_destroy_and_destroy_elements(valores, free);

    if (pcb == NULL) {
        log_error(logger, "CPU %d aviso EXIT pero no tenia PCB ejecutando", cpu->id_cpu);
        return;
    }
    
    log_info(logger, "## (%d) - Solicitó syscall: EXIT", pcb->pid);
    bloquear_proceso(cpu->pcb_ejecutando);
    liberar_cpu(cpu);

    t_syscall* syscall = syscall_exit_create(cpu->pcb_ejecutando, cpu->id_cpu);
    push_cola_pedidos_syscalls(syscall);
}

void manejar_quantum_completo(t_cpu *cpu) { //revisar. no el quantum lo maneja scheduler no cpu.
    t_pcb *pcb = cpu->pcb_ejecutando;

    // CPU devuelve un paquete cuando fue interrumpida por quantum: [pid, motivo_interrupcion]
    t_list *valores = recibir_paquete(cpu->socket_dispatch);

    if (list_size(valores) >= 2) {
        int pid_recibido = *((int *)list_get(valores, 0));
        int motivo = *((int *)list_get(valores, 1));

        log_debug(
            logger,
            "CPU %d devolvio PID %d por interrupcion. Motivo: %d",
            cpu->id_cpu,
            pid_recibido,
            motivo
        );
    }

    list_destroy_and_destroy_elements(valores, free);

    if (pcb == NULL) {
        log_error(logger, "CPU %d aviso fin de Quantum pero no tenia PCB ejecutando", cpu->id_cpu);
        return;
    }

    log_info(logger, "## (%d) - Desalojado por fin de quantum", pcb->pid);

    liberar_cpu(cpu);
    cambiar_estado_pcb(pcb, READY);
    push_cola_ready(pcb);
    sem_post(&sem_procesos_ready);
}


void manejar_sleep(t_cpu *cpu) {
    t_pcb *pcb = cpu->pcb_ejecutando;
    liberar_cpu(cpu);//revisar. corresponde aca?

    if (pcb == NULL) {
        log_error(logger, "CPU %d pidió SLEEP pero no tenía PCB ejecutando", cpu->id_cpu); revisar. que hacer con los datos que quedaron.
        return;
    }

    t_list *valores = recibir_paquete(cpu->socket_dispatch);

    if (list_size(valores) < 1) {
        log_error(logger, "SLEEP inválido: faltan parámetros");
        list_destroy_and_destroy_elements(valores, free);
        return;
    }

    int tiempo = *((int *)list_get(valores, 1));

    log_info(logger, "## (%d) - Solicitó syscall: SLEEP", pcb->pid);
    //bloquear_proceso(pcb);, esto lo hace el st_cheduler
    //liberar_cpu(cpu); esto lo hace el st_scheduler
    t_syscall* syscall = syscall_sleep_create(pcb->pid,cpu->id_cpu,tiempo);
    pcb->syscall=syscall;
    push_cola_pedidos_syscalls(syscall);//deberia pushearse una vez este bloqueado? proceso esta bloqueado? 

    list_destroy_and_destroy_elements(valores, free);
    return;
}

void manejar_stdin(t_cpu *cpu) {
    t_pcb *pcb = cpu->pcb_ejecutando;
    if (pcb == NULL) {
        log_error(logger, "CPU %d pidió STDIN pero no tenía PCB ejecutando", cpu->id_cpu);
        return;
    }
    t_list *valores = recibir_paquete(cpu->socket_dispatch);
    if (list_size(valores) < 2) {
        log_error(logger, "STDIN inválido: faltan parámetros");
        list_destroy_and_destroy_elements(valores, free);
        return;
    }
    int dir_fisica = *((int *)list_get(valores, 0));//base
    int tamanio = *((int *)list_get(valores, 1));

    cambiar_estado_pcb(pcb,BLOCK);
    liberar_cpu(cpu);

    log_info(logger, "## (%d) - Solicitó syscall: STDIN", pcb->pid);

    t_syscall* syscall = syscall_stdin_create(pcb->pid,cpu->id_cpu,tamanio,dir_fisica);
    push_cola_pedidos_syscalls(syscall);

    list_destroy_and_destroy_elements(valores, free);
    return;
   


}

void manejar_stdout(t_cpu *cpu) {
    t_pcb *pcb = cpu->pcb_ejecutando;

    if (pcb == NULL) {
        log_error(logger, "CPU %d pidió STDOUT pero no tenía PCB ejecutando", cpu->id_cpu);
        return;
    }

    t_list *valores = recibir_paquete(cpu->socket_dispatch);

    if (list_size(valores) < 2) {
        log_error(logger, "STDOUT inválido: faltan parámetros");
        list_destroy_and_destroy_elements(valores, free);
        return;
    }

    int dir_fisica = *((int *)list_get(valores, 0));
    int tamanio = *((int *)list_get(valores, 1));

    log_info(logger, "## (%d) - Solicitó syscall: STDOUT", pcb->pid);
    bloquear_proceso(pcb);
    liberar_cpu(cpu);

    t_syscall* syscall = syscall_stdout_create(pcb->pid,cpu->id_cpu,tamanio,dir_fisica);
    push_cola_pedidos_syscalls(syscall);

    list_destroy_and_destroy_elements(valores, free);
}



void push_cola_pedidos_syscalls(t_syscall* syscall){//push y sem_post(sem_pedidos_syscalls)
    pthread_mutex_lock(&mutex_cola_pedidos_syscalls);
    queue_push(cola_pedidos_syscalls,syscall);
    pthread_mutex_unlock(&mutex_cola_pedidos_syscalls);
    sem_post(&sem_pedidos_syscalls);
}

t_syscall* pop_cola_pedidos_syscalls(){
    t_syscall* syscall;
    pthread_mutex_lock(&mutex_cola_pedidos_syscalls);
    syscall=(t_syscall*) queue_pop(cola_pedidos_syscalls);
    pthread_mutex_unlock(&mutex_cola_pedidos_syscalls);
    return syscall;
}

t_syscall* t_sycall_create(t_syscall_code syscall_code,int pid, int id_origin_cpu,t_list* syscall_args){
    t_syscall* syscall = malloc(sizeof(t_syscall));
    syscall->syscall_code = syscall_code;
    syscall->pid = pid;
    syscall->id_origin_cpu = id_origin_cpu;
    syscall->syscall_args = syscall_args;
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


void* atender_syscalls(void* args)
{
    while (1) {
        sem_wait(&sem_pedidos_syscalls);
        t_syscall* syscall = pop_cola_pedidos_syscalls();
        if (syscall == NULL) continue;

        switch (syscall->syscall_code) {
            case SYSCALL_SLEEP: {
                push_pedido_cola_io(syscall, IO_SLEEP);
                break;
            }
            case SYSCALL_STDIN: {
                push_pedido_cola_io(syscall, IO_STDIN);
                break;
            }
            case SYSCALL_STDOUT: {
                t_paquete* paquete = crear_paquete(OP_KS_KM_READ,crear_buffer());
                agregar_a_paquete
                //push_pedido_cola_io(syscall, IO_STDOUT);
                break;
            }
            case SYSCALL_MUTEX_CREATE: {
                t_syscall_mutex_args* args= (t_syscall_mutex_args*) syscall->syscall_args;
                t_pcb* pcb = get_pcb_por_id(args->pid);

                pthread_mutex_lock(&mutex_mutexes);

                t_mutex_kernel *existente = buscar_mutex(nombre);

                if (existente != NULL)//intenta crear un mutex con nombre ya existente
                {
                    pthread_mutex_unlock(&mutex_mutexes);
                    log_error(logger, "PID %d intentó crear mutex [%s] con nombre ya existente", pcb->pid, args->nombre);
                    return;
                }

                t_mutex_kernel *nuevo = malloc(sizeof(t_mutex_kernel));
                nuevo->nombre = strdup(nombre);
                nuevo->pid_proceso_actual = -1;
                nuevo->cola_bloqueados = queue_create();
                list_add(lista_mutex, nuevo);

                pthread_mutex_unlock(&mutex_mutexes);

                break;
            }
            case SYSCALL_MUTEX_LOCK: {
                t_syscall_mutex_args* args= (t_syscall_mutex_args*) syscall->syscall_args;
                t_pcb* pcb = get_pcb_por_id(args->pid);

                pthread_mutex_lock(&mutex_mutexes);
                t_mutex_kernel* mutex = buscar_mutex(args->nombre);
                if (mutex == NULL){
                    pthread_mutex_unlock(&mutex_mutexes);
                    log_error(logger, "PID %d intentó usar mutex %s que no existe",args->pid, nombre);
                    t_syscall_destroy(syscall);
                    break;
                    
                }
                if (mutex->pid_proceso_actual == -1){//->El mutex/recurso no esta ocupado. Lo tomamos y pasamos proceso a READY
                    mutex->pid_proceso_actual = args->; 
                    pthread_mutex_unlock(&mutex_mutexes);
                    list_add( pcb->mutex_poseidos,mutex);
                   
                    cambiar_estado_pcb(pcb,READY);
                    push_proceso_cola_ready(pcb);
                    log_info(logger, "## (%d) Toma el Mutex <%s>", args->pid, nombre);
                    break;

                }
                
                //-> recurso ocupado -> bloqueamos proceso.
                
                queue_push(mutex->cola_bloqueados, pcb);
                
                recalcular_prioridad(get_pcb_por_id(mutex->pid_proceso_actual));

                pthread_mutex_unlock(&mutex_mutexes);

                log_info(logger, "## (%d) -Pidio: MUTEX_LOCK pero esta ocupado -> BLOCK", pcb->pid);
                bloquear_proceso(pcb);
                //liberar_cpu(cpu); //cpu fue liberada antes se supone.
                
                break;
            }
            case SYSCALL_MUTEX_UNLOCK: {
                t_syscall_mutex_args* args= (t_syscall_mutex_args*) syscall->syscall_args;
                t_pcb* pcb = get_pcb_por_id(args->pid);

                pthread_mutex_lock(&mutex_mutexes);

                t_mutex_kernel *mutex = buscar_mutex(args->nombre);
                if (mutex == NULL){
                    pthread_mutex_unlock(&mutex_mutexes);
                    log_error(logger, "PID %d intentó usar mutex %s que no existe",args->pid, nombre);
                    t_syscall_destroy(syscall);
                    break;
                }
                if (mutex->pid_proceso_actual != pcb->pid){//-> proceso intento liberar mutex que no posee.
                    pthread_mutex_unlock(&mutex_mutexes);
                    log_error(logger, "PID %d intentó liberar mutex %s que no posee", pcb->pid, nombre);
                
                    break;
                }
                //-> libera el mutex y miramos si hay procesos en cola.
                log_info(logger, "## (%d) Libera el Mutex %s", pcb->pid, args->nombre);
                if (queue_is_empty(mutex->cola_bloqueados))
                {
                    mutex->pid_proceso_actual = -1;
                    //recalcular_prioridad(pcb); hace falta? si esta vacia significa que no bloquea ningun recurso.
                    pthread_mutex_unlock(&mutex_mutexes);
                    break;
                }
                else //-> hay procesos en cola
                {
                    t_pcb* desbloqueado = queue_pop(mutex->cola_bloqueados);
                    mutex->pid_proceso_actual = desbloqueado->pid;
                    list_remove_element(pcb->mutex_poseidos,mutex);

                    recalcular_prioridad(pcb);

                    cambiar_estado_pcb(desbloqueado, READY);

                    desbloquear_proceso(desbloqueado);

                    log_info(logger, "## (%d) Toma el Mutex %s", desbloqueado->pid, nombre);
                }

                pthread_mutex_unlock(&mutex_mutexes);
                break;
            }
            case SYSCALL_MEM_ALLOC: {
                t_syscall_mem_alloc_args* args= (t_syscall_mem_alloc_args*) syscall->syscall_args;
                t_pcb* pcb = get_pcb_por_id(args->pid);
                t_paquete* paquete= crear_paquete(OP_KS_KM_SEGMENT_CREATE_REQUEST);
                agregar_a_paquete(paquete, &(args->pid), sizeof(int));
                agregar_a_paquete(paquete, &(args->id_segmento), sizeof(int));   
                agregar_a_paquete(paquete, &(args->size_segmento), sizeof(int));   
                enviar_paquete(paquete, conexion_memoria);
                
                break;
            }
            case SYSCALL_MEM_FREE: {
                t_syscall_mem_free_args* args= (t_syscall_mem_free_args*) syscall->syscall_args;
                t_pcb* pcb = get_pcb_por_id(args->pid);
                t_paquete* paquete= crear_paquete(OP_KS_KM_SEGMENT_FREE_REQUEST);
                agregar_a_paquete(paquete, &(args->pid), sizeof(int));
                agregar_a_paquete(paquete, &(args->id_segmento), sizeof(int));    
                enviar_paquete(paquete, conexion_memoria);
                
                break;
            }
            case SYSCALL_INIT_PROC: {
                t_list* init_args = syscall->syscall_args;
                if (init_args != NULL) {
                    char* path = (char*)list_get(init_args, 0);
                    int prioridad = *((int*)list_get(init_args, 1));
                    t_pcb *nuevo_pcb = crear_pcb(path, prioridad);
                    register_pcb(nuevo_pcb);

                    log_info(logger, "## (%d) Se crea el proceso - Estado: NEW", nuevo_pcb->pid);

                    avisar_creacion_proceso_a_memoria(nuevo_pcb);

                    pthread_mutex_lock(&mutex_new);
                    queue_push(cola_new, nuevo_pcb);
                    pthread_mutex_unlock(&mutex_new);

                    sem_post(&sem_procesos_new);
                }
                break;
            }
            case SYSCALL_EXIT: {
                int pid = -1;
                if (syscall->syscall_args != NULL) {
                    t_list* exit_args = syscall->syscall_args;
                    pid = *((int*)list_get(exit_args, 0));
                }

                t_pcb* pcb = get_pcb_por_id(pid);
                if (pcb != NULL) {
                    cambiar_estado_pcb(pcb, EXIT);

                    pthread_mutex_lock(&mutex_exit);
                    queue_push(cola_exit, pcb);
                    pthread_mutex_unlock(&mutex_exit);

                    log_info(logger, "## (%d) finalizó su ejecución con motivo de SUCCESS", pcb->pid);//revisar

                }
                break;
            }
            default: {
                break;
            }
        }

        t_syscall_destroy(syscall);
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

t_syscall* syscall_init_proc_create(int pid, int id_origin_cpu, const char* path, int prioridad){
    t_syscall_init_proc_args* args= malloc(sizeof(t_syscall_stdout_args));
    args->pid=pid;
    args->id_origin_cpu=id_origin_cpu;
    args->prioridad=prioridad;
    args->path=path;
    
    t_syscall* syscall=malloc(sizeof(t_syscall));
    syscall->syscall_code=SYSCALL_INIT_PROC;
    syscall->syscall_args=args;
    return syscall;
}

t_syscall* syscall_exit_create(int pid, int id_origin_cpu){
    t_syscall* syscall=malloc(sizeof(t_syscall));
    syscall->syscall_code=SYSCALL_EXIT;
    syscall->syscall_args=NULL;
    return syscall;
}

t_syscall* syscall_mutex_create(int pid, int id_origin_cpu, t_syscall_code tipo_syscall, const char* nombre){
    t_syscall_mutex_lock_args* args=malloc(sizeof(t_syscall_mutex_lock_args));
    args->nombre=nombre;
    t_syscall* syscall=malloc(sizeof(t_syscall));
    syscall->syscall_code=tipo_syscall;
    syscall->syscall_args=args;

    return syscall;
}

//revisar de aca pa abajo
t_syscall* syscall_mem_alloc_create(int pid, int id_origin_cpu, int id_segmento, int size_segmento){
    t_syscall_mem_alloc_args* args=malloc(sizeof(t_syscall_mem_alloc_args));
    args->id_segmento=id_segmento;
    args->size_segmento=size_segmento;
    t_syscall* syscall=malloc(sizeof(t_syscall));
    syscall->syscall_code=SYSCALL_MEM_ALLOC;
    syscall->syscall_args=args;
    return syscall;
}

t_syscall* syscall_mem_free_create(int pid, int id_origin_cpu, int id_segmento){
    t_syscall_mem_free_args* args=malloc(sizeof(t_syscall_mem_free_args));
    args->id_segmento=id_segmento;
    t_syscall* syscall=malloc(sizeof(t_syscall));
    syscall->syscall_code=SYSCALL_MEM_FREE;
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

