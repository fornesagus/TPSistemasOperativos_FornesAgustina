#include "procesos.h"
#include "kernel_scheduler.h"
//PCB/PROCESOS

int generar_pid(){
    return contador_pid++;//revisar,hacer mutex
}

t_pcb *crear_pcb(char *path, int prioridad)
{
    t_pcb *pcb = malloc(sizeof(t_pcb));
    pcb->pid = generar_pid();
    pcb->pc = 0;
    pcb->prioridad_original = prioridad;
    pcb->prioridad_actual=prioridad;
    pcb->estado = NEW;
    pcb->path = strdup(path); // Duplicamos el string para que tenga su propia memoria
    pcb->mutex_poseidos=list_create();
    pcb->blocked_since;//no se inicializa.
    pcb->suspended_since;//no se actualiza.
    pcb->syscall=NULL;
    return pcb;
}
t_pcb* get_pcb_por_id(int id){
    dictionary_get(g_pcb_table,id);
}

void register_pcb(t_pcb* pcb){
    dictionary_put(g_pcb_table,pcb->pid,pcb);
}

void enviar_dispatch_a_cpu(t_cpu *cpu, t_pcb *pcb)
{
    t_paquete *paquete = crear_paquete(OP_KS_CPU_DISPATCH, crear_buffer());
    agregar_a_paquete(paquete, &(pcb->pid), sizeof(int));
    enviar_paquete(paquete, cpu->socket_dispatch);
    destruir_paquete(paquete);
}

void cambiar_estado_pcb(t_pcb *pcb, estadoProceso nuevo_estado)//ademas si es bloqueado/suspendido agrega el instante.
{
    estadoProceso anterior = pcb->estado;
    pcb->estado = nuevo_estado;
    log_info(logger,
             "## (%d) Pasa del estado %s al estado %s",
             pcb->pid,
             estado_a_string(anterior),
             estado_a_string(nuevo_estado));

    //revisar. agregar que en caso de pasar a estar bloqueado debemos guardar el instante.
}

estadoProceso leer_estado_pcb(t_pcb* pcb){
    return pcb->estado;
}

char *estado_a_string(estadoProceso estado)
{
    switch (estado)
    {
    case NEW:
        return "NEW";
    case READY:
        return "READY";
    case EXEC:
        return "EXEC";
    case BLOCK:
        return "BLOCK";
    case SUSP_READY:
        return "SUSP. READY";
    case SUSP_BLOCK:
        return "SUSP. BLOCK";
    case EXIT:
        return "EXIT";
    default:
        return "UNKNOWN";
    }
}




void bloquear_proceso(t_pcb* pcb){//EXEC->BLOCK. No libera la cpu
    //enviar_cod_op(pcb->cpu->socket_interrupt,OP_KS_CPU_INTERRUP);
    pcb->blocked_since=current_time();
    //liberar_cpu(pcb->cpu);//mover fuera, hacia el st_cheduler para que este decida si debe liberar o no la cpu
    cambiar_estado_pcb(pcb,BLOCK);
    pthread_mutex_lock(m);
    queue_push(cola_block,pcb);
    pthread_mutex_lock(mutex_block);
   
    pthread_cond_signal(&cond_cola_block);//indicamos cambio en la cola para el planificador de mediano plazo.//revisar posible fuga de señales
}
//liberar_cpu();


void interrumpir_proceso(t_pcb* pcb){//EXEC->READY
    cambiar_estado_pcb(pcb,READY);
    push_cola_ready(pcb);
    t_cpu* cpu= get_cpu_por_pid(pcb->pid);
    if (cpu ==NULL)
    {
        return;//hacer log?
    }
    
    liberar_cpu(cpu);
}
void desalojar_proceso(t_pcb* best_pcb, t_pcb* worts_pcb){
    t_cpu* =get_cpu_por_pid(worts_pcb->pid);
    if(cpu->pcb_ejecutando !=NULL){//paraa interrupciones consecutivas esto creo que lo arregla
        interrumpir_proceso(cpu->pcb_ejecutando);//internamente hace push y tira evento replanificar.
    }
    
    //no marcamos como libre y cambia de proceso.
    enviar_dispatch_a_cpu(cpu, best_cpu);//envia mensaje 
    cpu->pcb_ejecutando=best_pcb;s
    cambiar_estado_pcb(best_pcb,EXEC);
    
    // Verificar si corresponde RR
    if (algoritmo_planificacion =!CMN)
    {
        t_list_ready* cola = list_get(lista_colas_ready,0);
    }
    else{
        t_list_ready* cola = list_get(lista_colas_ready, pcb->prioridad_actual);
    }
        
    if (cola != NULL && cola->algoritmo == RR)
    {
        t_quantum_args* args = t_quantum_args_create(cpu, cpu->dispatch_id);

        pthread_t t;
        pthread_create(&t, NULL, reloj_quantum, args);
        pthread_detach(t);
    }

}
void desbloquear_proceso(t_pcb* pcb){ //revisar si usar mutex.
    estadoProceso estado_actual= leer_estado_pcb(pcb);

    if (pcb == NULL) {
        //set_io_libre(io);
        return;
    }
    
    if (estado_actual==BLOCK)
    {
        log_info(logger, "## (%d) finalizó Evento y pasa a READY", pcb->pid);
        cambiar_estado_pcb(pcb, READY);
        push_cola_ready(pcb);
        //sem_post(&sem_procesos_ready);

        return;
    }
    if (estado_actual==SUSP_BLOCK)
    {
        log_info(logger, "## (%d) finalizó Evento y pasa a SUSP_READY", pcb->pid);
        cambiar_estado_pcb(pcb,SUSP_READY);
        return;
    }
    
}
void suspender_proceso(t_pcb* pcb){ //agrega el instante que fue suspendido y cambia el estado a SUSP_BLOCK
    pcb->suspended_since=current_time_ms();
    cambiar_estado_pcb(pcb,SUSP_BLOCK);

    pthread_mutex_lock(mutex_block);
    queue_pop(cola_block);
    pthread_mutex_lock(mutex_block);

    add_proceso_a_suspendidos(pcb);
    t_paquete* paquete= crear_paquete(OP_KS_KM_SUSP_PROCESS,crear_buffer());//revisar.
    agregar_a_paquete(paquete,pcb->pid,sizeof(int));
    enviar_paquete(paquete,conexion_memoria);
}
void desuspender_proceso(t_pcb* pcb){
    //pcb->suspended_since=current_time_ms();
    cambiar_estado_pcb(pcb,SUSP_BLOCK);

    pthread_mutex_lock(mutex_procesos_susp);
    list_get(lista_procesos_susp,0);
    pthread_mutex_lock(mutex_procesos_susp);
}
void add_proceso_a_suspendidos(t_pcb* pcb){
    pthread_mutex_lock(mutex_procesos_susp);
    list_add_sorted(lista_procesos_susp,pcb,comparador_prioridad_time_susp);//revisar, implementar comparador para que ordene segun id (ante igual ids gana el de mayor tiempo suspendido).
    pthread_mutex_unlock(mutex_procesos_susp);
}

uint64_t tiempo_bloqueado_proceso(t_pcb* pcb) {
    return current_time_ms() - timespec_to_ms(pcb->blocked_since);
}
uint64_t timespec_to_ms(struct timespec ts) {
    return (uint64_t)ts.tv_sec * 1000 +
           (uint64_t)ts.tv_nsec / 1000000;
}
uint64_t current_time_ms(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);

    return (uint64_t)ts.tv_sec * 1000 +
           (uint64_t)ts.tv_nsec / 1000000;
}
struct timespec current_time(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);

    return ts;
}