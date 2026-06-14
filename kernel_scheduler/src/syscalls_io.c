#include "syscalls_io.h"

#include "planificacion.h"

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

//hace BLOCK → READY / SUSP_BLOCK -> SUSP_READY. y ademas libera el io.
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
        io->libre = true;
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
    
    set_io_libre(io);
}

t_io_kernel* get_io_libre(tipo_io_KS tipo) {
    pthread_mutex_lock(&mutex_IOs);

    for (int i = 0; i < list_size(ios_conectadas); i++) {
        t_io_kernel *io = list_get(ios_conectadas, i);

        if (io->tipo == tipo && io->libre) {
            io->libre = false;
            pthread_mutex_unlock(&mutex_IOs);
            return io;
        }
    }

    pthread_mutex_unlock(&mutex_IOs);
    return NULL;
}
void set_io_ocupada(t_io_kernel* io, t_pcb* pcb){ //no usa, mutex
    io->pcb_bloqueado = pcb;
    io->libre=false; //revisar. ya lo hace get_io_libre().
    return;
}

void set_io_libre (t_io_kernel* io){
    io->pcb_bloqueado = NULL;
    io->libre=true;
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

void push_pedido_cola_io (t_pedido_io* pedido_io, tipo_io_KS tipo_io){
    switch (tipo_io) {
        case IO_SLEEP:{
            pthread_mutex_lock(g_cola_io_sleep->mutex);
            queue_push(g_cola_io_sleep->queue,pedido_io);
            pthread_mutex_unlock(g_cola_io_sleep->mutex);
            
            break; 
        }
        case IO_STDIN:{
            pthread_mutex_lock(g_cola_io_sleep->mutex);
            queue_push(g_cola_io_stdin->queue, pedido_io);
            pthread_mutex_unlock(g_cola_io_sleep->mutex);
            break;
        }
        case IO_STDOUT:{
            pthread_mutex_lock(g_cola_io_sleep->mutex);
            queue_push(g_cola_io_stdout->queue, pedido_io);
            pthread_mutex_unlock(g_cola_io_sleep->mutex);
            break;
        }
        
        
        default:
            break;
    }
}
t_pedido_io* pop_pedido_cola_io (tipo_io_KS tipo_io){

    t_pedido_io* pedido_io=NULL;
    switch (tipo_io) {
        case IO_SLEEP:{
            pthread_mutex_lock(g_cola_io_sleep->mutex);
            if (!queue_is_empty( g_cola_io_sleep))
            {   
                pedido_io= queue_pop(g_cola_io_sleep->queue,pedido_io);
                break;
            }
            pthread_mutex_unlock(g_cola_io_sleep->mutex);
            
            break; 
        }
        case IO_STDIN:{
            pthread_mutex_lock(g_cola_io_stdin->mutex);
            if (!queue_is_empty( g_cola_io_stdin))
            {   
                pedido_io= queue_pop(g_cola_io_stdin->queue, pedido_io);
                break;
            }
            
            pthread_mutex_unlock(g_cola_io_stdin->mutex);
            break;
        }
        case IO_STDOUT:{
            pthread_mutex_lock(g_cola_io_stdout->mutex);
            if (!queue_is_empty( g_cola_io_stdout))
            {   
                pedido_io= queue_pop(g_cola_io_stdout->queue, pedido_io);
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

    t_io_kernel *io = get_io_libre(IO_SLEEP);

    if (io == NULL) {
        log_error(logger, "No hay IO SLEEP disponible");
        t_pedido_io* pedido_io= t_pedido_io_create(pcb->pid,0,0,tiempo);
        push_pedido_cola_io(pedido_io,IO_SLEEP); //dentro ya protege la lista con mutex.

        list_destroy_and_destroy_elements(valores, free);
        return;
    }
    set_io_ocupada(io,pcb);

    t_paquete *paquete = crear_paquete(OP_KS_IO_SLEEP, crear_buffer());

    agregar_a_paquete(paquete, &tiempo, sizeof(int));
    agregar_a_paquete(paquete, &(pcb->pid), sizeof(int));

    enviar_paquete(paquete, io->socket);

    destruir_paquete(paquete);
    list_destroy_and_destroy_elements(valores, free);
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

    int direccion_fisica = *((int *)list_get(valores, 0));//base
    int tamanio = *((int *)list_get(valores, 1));

    log_info(logger, "## (%d) - Solicitó syscall: STDIN", pcb->pid);

    pthread_mutex_lock(mutex_IOs);

    t_io_kernel *io = get_io_libre(IO_STDIN);

    if (io == NULL) {
        log_error(logger, "No hay IO STDIN disponible");

        push_pedido_cola_io(pcb,IO_STDIN); //dentro ya protege la lista con mutex.

        list_destroy_and_destroy_elements(valores, free);
        pthread_mutex_unlock(mutex_IOs);
        return;
    }
    set_io_ocupada(io,pcb);
    pthread_mutex_unlock(mutex_IOs);

    t_paquete *paquete = crear_paquete(OP_KS_IO_STDIN, crear_buffer());

    agregar_a_paquete(paquete, &tamanio, sizeof(int));
    agregar_a_paquete(paquete, &(pcb->pid), sizeof(int));
    enviar_paquete(paquete, io->socket);

    destruir_paquete(paquete);
    list_destroy_and_destroy_elements(valores, free);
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

    t_paquete *paquete = crear_paquete(OP_KS_KM_READ, crear_buffer());

    agregar_a_paquete(paquete, &(pcb->pid), sizeof(int));
    agregar_a_paquete(paquete, dir_fisica, sizeof(int));
    agregar_a_paquete(paquete, &tamanio, sizeof(int));
    

    enviar_paquete(paquete,conexion_memoria);

    destruir_paquete(paquete);
    list_destroy_and_destroy_elements(valores, free);

    // Más adelante direccion_logica y tamanio se usan para pedirle a Memory.
    (void)direccion_logica;
    (void)tamanio;
}

t_pedido_io* t_pedido_io_create(int pid,int total_a_leer, int dir_fisica, int sleep_ms){
    t_pedido_io* pedido_io= malloc(sizeof(t_pedido_io));
    pedido_io->pid=pid;
    pedido_io->total_a_leer=total_a_leer;
    pedido_io->dir_fisica=dir_fisica;
    pedido_io->sleep_ms=sleep_ms;

    return pedido_io;
}