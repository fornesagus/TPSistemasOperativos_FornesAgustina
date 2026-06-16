#include "syscalls_io.h"



//SYSCALLS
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

    char *path_nuevo = strdup((char *)list_get(valores, 1));
    int prioridad = *((int *)list_get(valores, 2));

    log_info(logger, "## (%d) - Solicitó syscall: INIT_PROC", pcb_actual->pid);

    t_pcb *nuevo_pcb = crear_pcb(path_nuevo, prioridad);
    register_pcb(pcb_nuevo);

    log_info(logger, "## (%d) Se crea el proceso - Estado: NEW", nuevo_pcb->pid);

    avisar_creacion_proceso_a_memoria(nuevo_pcb);

    pthread_mutex_lock(&mutex_new);
    queue_push(cola_new, nuevo_pcb);
    pthread_mutex_unlock(&mutex_new);

    sem_post(&sem_procesos_new);

    free(path_nuevo);
    list_destroy_and_destroy_elements(valores, free);

    // INIT_PROC crea otro proceso, pero el proceso actual NO se bloquea ni finaliza.
    // La CPU debería seguir ejecutando el proceso actual.
}

void manejar_exit(t_cpu *cpu) {
    t_pcb *pcb = cpu->pcb_ejecutando;

    // CPU manda un paquete junto con el opcode de EXIT.
    // No lo usamos pero hay que "consumirlo" para no dejar basura en el socket.
    t_list *valores = recibir_paquete(cpu->socket_dispatch);
    list_destroy_and_destroy_elements(valores, free);

    if (pcb == NULL) {
        log_error(logger, "CPU %d aviso EXIT pero no tenia PCB ejecutando", cpu->id_cpu);
        return;
    }

    log_info(logger, "## (%d) - Solicitó syscall: EXIT", pcb->pid);

    cambiar_estado_pcb(pcb, EXIT);

    //

    pthread_mutex_lock(&mutex_exit);
    queue_push(cola_exit, pcb);
    pthread_mutex_unlock(&mutex_exit);

    log_info(logger, "## (%d) finalizó su ejecución con motivo de SUCCESS", pcb->pid);

    liberar_cpu(cpu);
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

void manejar_io_desde_cpu(t_cpu *cpu) {
    t_pcb *pcb = cpu->pcb_ejecutando;

    if (pcb == NULL) {
        log_error(logger, "CPU %d pidio IO pero no tenia PCB ejecutando", cpu->id_cpu);
        return;
    }

    log_info(logger, "## (%d) - Solicito syscall: IO", pcb->pid);

    cambiar_estado_pcb(pcb, BLOCK);

    pthread_mutex_lock(&mutex_block);
    queue_push(cola_block, pcb);
    pthread_mutex_unlock(&mutex_block);

    liberar_cpu(cpu);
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

    cambiar_estado_pcb(pcb,BLOCK);
    liberar_cpu(cpu);

    pthread_mutex_lock(&mutex_block);
    queue_push(cola_block, pcb);
    pthread_mutex_unlock(&mutex_block);

    t_syscall_io_sleep* args=t_syscall_io_sleep_create(cpu->pcb_ejecutando->pid,tiempo);
    t_syscall* syscall=t_sycall_create(SYSCALL_SLEEP,cpu->id_cpu,args);
    push_cola_pedidos_syscalls(syscall);
    sem_post(sem_pedidos_syscalls);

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
    
    t_syscall_io_stdin* args= t_syscall_io_stdin_create(cpu->pcb_ejecutando->pid,tamanio,dir_fisica);
    t_syscall* syscall=t_sycall_create(SYSCALL_STDIN,cpu->id_cpu,args);
    push_cola_pedidos_syscalls(syscall);
    sem_post(sem_pedidos_syscalls);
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

    t_syscall_io_stdout* args= t_syscall_io_stdout_create(cpu->pcb_ejecutando->pid,tamanio,dir_fisica);
    t_syscall* syscall=t_sycall_create(SYSCALL_STDOUT,cpu->id_cpu,args);
    push_cola_pedidos_syscalls(syscall);
    sem_post(sem_pedidos_syscalls);
    list_destroy_and_destroy_elements(valores, free);
}

void finalizar_io(t_io_kernel *io) {
    if (io == NULL) {
        log_error(logger, "Se intentó finalizar una IO nula");
        return;
    }
    
    t_pcb *pcb = io->pcb_bloqueado;
    //revisar.implementar mutex_sobre el proceso? ya que despues de leer el estado en este momento puedo haberse suspendido.
    estadoProceso estado_actual= leer_estado_pcb(pcb);

    if (pcb == NULL) {
        log_error(logger, "La IO finalizó pero no tenía PCB bloqueado asociado");
        //set_io_libre(io);
        return;
    }
    
    if (estado_actual==BLOCK)
    {
        log_info(logger, "## (%d) finalizó IO y pasa a READY", pcb->pid);

        cambiar_estado_pcb(pcb, READY);

        push_cola_ready(pcb);
        sem_post(&sem_procesos_ready)
    }
    if (estado_actual==SUSP_BLOCK)
    {
        cambiar_estado_pcb(pcb,SUSP_READY);
    }
    
    
}



t_io_kernel* get_io_libre(tipo_io_KS tipo) { //devuelve puntero a un io_libre marcandolo como ocupado, si no hay libre devuelve null.
    pthread_mutex_lock(&mutex_IOs);

    for (int i = 0; i < list_size(ios_conectadas); i++) {
        t_io_kernel *io = list_get(ios_conectadas, i);

        if (io->tipo == tipo && io->libre) {
            set_io_ocupada(io)
            pthread_mutex_unlock(&mutex_IOs);
            return io;
        }
    }

    pthread_mutex_unlock(&mutex_IOs);
    return NULL;
}
void set_io_ocupada(t_io_kernel* io){ //no usa mutex
    io->libre=false; 
    return;
}

void set_io_libre (t_io_kernel* io){ //marca io como libre. Hace sem_post del semaforo correspondiente;

    pthread_mutex_lock(mutex_IOs);revisar.pregunatar uso de mutex
    io->pcb_bloqueado = NULL;
    io->libre=true;
    pthread_mutex_unlock(mutex_IOs);
    switch (io->tipo)
    {
    case IO_SLEEP:{
        sem_post(sem_io_libres_sleep);
        break;
    }
    case IO_STDIN:{
        sem_post(sem_io_libres_stdin);
        break;
    }
    case IO_STDOUT:{
        sem_post(sem_io_libres_stdout;
        break;
    }
    default:
        break;
    }

    return;
}
// ## EXEC → BLOCK
void bloqueado_io(t_cpu *cpu) {
    t_pcb *pcb = cpu->pcb_ejecutando;

    if (pcb == NULL) {
        log_error(logger, "CPU %d pidió IO pero no tenía PCB ejecutando", cpu->id_cpu);
        return;
    }

    cambiar_estado_pcb(pcb, BLOCK);

    pthread_mutex_lock(&mutex_block);
    queue_push(cola_block, pcb);
    pthread_mutex_unlock(&mutex_block);

    liberar_cpu(cpu);
}

void push_pedido_cola_io (void* pedido_io, tipo_io_KS tipo_io){
    switch (tipo_io) {
        case IO_SLEEP:{
            pthread_mutex_lock(cola_pedidos_io_sleep->mutex);
            queue_push(cola_pedidos_io_sleep->queue,pedido_io);
            pthread_mutex_unlock(cola_pedidos_io_sleep->mutex);
            
            break; 
        }
        case IO_STDIN:{
            pthread_mutex_lock(cola_pedidos_io_sleep->mutex);
            queue_push(cola_pedidos_io_stdin->queue, pedido_io);
            pthread_mutex_unlock(cola_pedidos_io_sleep->mutex);
            break;
        }
        case IO_STDOUT:{
            pthread_mutex_lock(cola_pedidos_io_sleep->mutex);
            queue_push(cola_pedidos_io_stdout->queue, pedido_io);
            pthread_mutex_unlock(cola_pedidos_io_sleep->mutex);
            break;
        }
        
        
        default:
            break;
    }
}
void* pop_pedido_cola_io (tipo_io_KS tipo_io){ //va void ya que puede devolver cualquiera de los 3 tipos de io,

    void* pedido_io=NULL;
    switch (tipo_io) {
        case IO_SLEEP:{
            pthread_mutex_lock(cola_pedidos_io_sleep->mutex);
            if (!queue_is_empty(cola_pedidos_io_sleep))
            {   
                pedido_io= queue_pop(cola_pedidos_io_sleep->queue,pedido_io);
                break;
            }
            pthread_mutex_unlock(cola_pedidos_io_sleep->mutex);
            
            break; 
        }
        case IO_STDIN:{
            pthread_mutex_lock(cola_pedidos_io_stdin->mutex);
            if (!queue_is_empty(cola_pedidos_io_stdin))
            {   
                pedido_io= queue_pop(cola_pedidos_io_stdin->queue, pedido_io);
                break;
            }
            
            pthread_mutex_unlock(cola_pedidos_io_stdin->mutex);
            break;
        }
        case IO_STDOUT:{
            pthread_mutex_lock(cola_pedidos_io_stdout->mutex);
            if (!queue_is_empty(cola_pedidos_io_stdout))
            {   
                pedido_io= queue_pop(cola_pedidos_io_stdout->queue, pedido_io);
                break;
            }
            
            pthread_mutex_unlock(cola_pedidos_io_stdout->mutex);
            break;
        }
    
        default:
            break;
    }

    return pedido_io;
}

void push_cola_pedidos_syscalls(t_syscall* syscall){
    pthread_mutex_lock(mutex_cola_pedidos_syscalls);
    queue_push(cola_pedidos_syscalls,syscall);
    pthread_mutex_lock(mutex_cola_pedidos_syscalls);

}

t_syscall* pop_cola_pedidos_syscalls(){
    t_syscall* syscall;
    pthread_mutex_lock(mutex_cola_pedidos_syscalls);
    syscall=(t_syscall*) queue_pop(cola_pedidos_syscalls);
    pthread_mutex_lock(mutex_cola_pedidos_syscalls);
    return syscall;
}

void* peak_pedido_cola_io (tipo_io_KS tipo_io){ //va void ya que puede devolver cualquiera de los 3 tipos de io,

    void* pedido_io=NULL;
    switch (tipo_io) {
        case IO_SLEEP:{
            pthread_mutex_lock(g_cola_io_sleep->mutex);
            if (!queue_is_empty( g_cola_io_sleep))
            {   
                pedido_io= queue_peak(g_cola_io_sleep->queue,pedido_io);
           
            pthread_mutex_unlock(g_cola_io_sleep->mutex);
            
            break; 
        }
        case IO_STDIN:{
            pthread_mutex_lock(g_cola_io_stdin->mutex);
            if (!queue_is_empty( g_cola_io_stdin))
            {   
                pedido_io= queue_peek(g_cola_io_stdin->queue, pedido_io);
                break;
            }
            
            pthread_mutex_unlock(g_cola_io_stdin->mutex);
            break;
        }
        case IO_STDOUT:{
            pthread_mutex_lock(g_cola_io_stdout->mutex);
            if (!queue_is_empty( g_cola_io_stdout))
            {   
                pedido_io= queue_peek(g_cola_io_stdout->queue, pedido_io);
                break;
            }
            
            pthread_mutex_unlock(g_cola_io_stdout->mutex);
            break;
        }
    
        default:
            break;
    }

        return pedido_io;
    }
}


t_syscall* t_sycall_create(t_syscall_code syscall_code,int id_origin_cpu,void* syscall_args){
    t_syscall* syscall=malloc(t_syscall);
    syscall->syscall_code= syscall_code;
    syscall->id_origin_cpu= id_origin_cpu;
    syscall->syscall_args=syscall_args;

}
t_syscall_io_sleep* t_syscall_io_sleep_create(int pid, int sleep_ms){
    t_syscall_io_sleep* pedido_io= malloc(sizeof(t_syscall_io_sleep));
    pedido_io->pid=pid;
    pedido_io->sleep_ms=sleep_ms;
    return pedido_io;
}
t_syscall_io_stdin* t_syscall_io_stdin_create(int pid, int size, int dir_fisica){
    t_syscall_io_stdin* pedido_io= malloc(sizeof(t_syscall_io_stdin));
    pedido_io->pid=pid;
    pedido_io->total_a_leer=size;
    pedido_io->dir_fisica;
    return pedido_io;
}
t_syscall_io_stdout* t_syscall_io_stdout_create(int pid, int size, int dir_fisica){
    t_syscall_io_stdout* pedido_io= malloc(sizeof(t_syscall_io_stdout));
    pedido_io->pid=pid;
    pedido_io->size_a_leer=size;
    pedido_io->dir_fisica=dir_fisica;
    pedido_io->texto_io=NULL;
    return pedido_io;
}

//de momento no necsitan destroy individuales ya que todos guardan campos simples, con free alcanza.
void t_syscall_destroy(t_syscall* syscall){
    if (syscall == NULL) {
        return;
    }
    
    switch (syscall->syscall_code)
    {
    case SYSCALL_SLEEP:
        if (syscall->syscall_args != NULL) {
            free(syscall->syscall_args);  // t_syscall_io_sleep
        }
        break;
    
    case SYSCALL_STDIN:
        if (syscall->syscall_args != NULL) {
            free(syscall->syscall_args);  // t_syscall_io_stdin
        }
        break;
    
    case SYSCALL_STDOUT: {
        if (syscall->syscall_args != NULL) {
            t_syscall_io_stdout* args = (t_syscall_io_stdout*)syscall->syscall_args;
            if (args->texto_io != NULL) {
                free(args->texto_io);
            }
            free(syscall->syscall_args);  // t_syscall_io_stdout
        }
        break;
    }
    
    case SYSCALL_MUTEX_LOCK:
    case SYSCALL_MUTEX_UNLOCK:
    case SYSCALL_MEM_ALLOC:
    case SYSCALL_MEM_FREE:
    case SYSCALL_INIT_PROC:
    case SYSCALL_EXIT:
    default:
        if (syscall->syscall_args != NULL) {
            free(syscall->syscall_args);
        }
        break;
    }
    
    free(syscall);
}

