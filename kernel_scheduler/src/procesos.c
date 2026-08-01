#include "procesos.h"
//PCB/PROCESOS

int generar_pid(){
    return contador_pid++;//revisar,hacer mutex
}

t_pcb *crear_pcb(char *nombre_archivo, int prioridad)
{
    t_pcb *pcb = malloc(sizeof(t_pcb));
    pcb->pid = generar_pid();
    pcb->prioridad_original = prioridad;
    pcb->prioridad_actual=prioridad;
    pcb->estado = NEW;
    pcb->path = strdup(nombre_archivo); // Duplicamos el string para que tenga su propia memoria
    pcb->mutex_poseidos=list_create();
    pcb->blocked_since;//no se inicializa.
    pcb->suspended_since;//no se actualiza.
    pcb->syscall=NULL;
    pcb->cpu_preferida=NULL;
    pcb->desuspension_en_curso = false;
    return pcb;
}

t_pcb* get_pcb_por_id(int id) {
    char* char_id = string_itoa(id);

    pthread_mutex_lock(&mutex_pcb_table);
    t_pcb* pcb = dictionary_get(pcb_table, char_id);
    pthread_mutex_unlock(&mutex_pcb_table);

    free(char_id);
    return pcb;
}

void register_pcb(t_pcb* pcb){
    char* char_id=string_itoa(pcb->pid); //no se libera por que lo necesit el diccionario.
    pthread_mutex_lock(&mutex_pcb_table);
    dictionary_put(pcb_table,char_id,pcb);
    pthread_mutex_unlock(&mutex_pcb_table);
}
void recalcular_prioridad(t_pcb* pcb) {
    // revisa los recursos tomados por el proceso y si existe algun proceso bloqueado de mayor prioridad (menor numero) por alguno de los recursos tomados entonces heredara la mayor prioridad.
    int prioridad = pcb->prioridad_original;
    int prioridad_actual = pcb->prioridad_actual;
    for(int i = 0; i < list_size(pcb->mutex_poseidos); i++)
    {
        t_mutex_kernel* mutex = list_get(pcb->mutex_poseidos, i);

        int cantidad_bloqueados =queue_size(mutex->cola_bloqueados);

        for(int j = 0; j < cantidad_bloqueados; j++)
        {
            t_pcb* bloqueado = list_get(mutex->cola_bloqueados->elements,j);

            if(bloqueado->prioridad_actual < prioridad)
            {
                prioridad = bloqueado->prioridad_actual;
            }
        }
    }

    pcb->prioridad_actual = prioridad;

    if (prioridad != prioridad_actual && pcb->estado == READY && algoritmo_planificacion == CMN)
    {
        // Si la prioridad cambió y el proceso está en READY, debemos reordenar la cola de READY
        remove_cola_ready(pcb);
        push_cola_ready(pcb);
    }
    if (prioridad != prioridad_actual) log_info(logger, "## %d Cambio de prioridad: %d - %d", pcb->pid, prioridad_actual, prioridad);
}



void cambiar_estado_pcb(t_pcb *pcb, estadoProceso nuevo_estado)//ademas si es bloqueado/suspendido agrega el instante.
{
    estadoProceso anterior = pcb->estado;
    pcb->estado = nuevo_estado;
    //log_obligatorio_5
    log_info(logger, "## (%d) Pasa del estado %s al estado %s", 
        pcb->pid, estado_a_string(anterior), estado_a_string(nuevo_estado));;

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

    pcb->blocked_since=current_time();
    //liberar_cpu(pcb->cpu);//mover fuera, hacia el st_cheduler para que este decida si debe liberar o no la cpu
    cambiar_estado_pcb(pcb,BLOCK);
    pthread_mutex_lock(&mutex_block);
    queue_push(cola_block,pcb);
    pthread_mutex_unlock(&mutex_block);
    pthread_cond_signal(&cond_cola_block);//indicamos cambio en la cola para el planificador de mediano plazo.//revisar posible fuga de señales
}
//liberar_cpu();


void interrumpir_proceso(t_pcb* pcb){//EXEC->READY. Usar en su lugar interrumpir_cpu(), tratamos de descontinuar esta funcion.
    cambiar_estado_pcb(pcb,READY);
    push_cola_ready(pcb);
    t_cpu* cpu= get_cpu_por_pid(pcb->pid);
    if (cpu ==NULL)
    {
        return;//hacer log?
    }
    liberar_cpu(cpu);
}
void desalojar_proceso(t_pcb* best_pcb, t_cpu* cpu) {
    if (best_pcb == NULL || cpu == NULL) {
        return;
    }

    pthread_mutex_lock(&mutex_lista_cpu);

    t_pcb* pcb_desalojado = cpu->pcb_ejecutando;

    if (pcb_desalojado == NULL) {
        log_warning(logger,"Desalojar proceso - no hay pcb ejecutando");
        pthread_mutex_unlock(&mutex_lista_cpu);
        return;
    }

    cpu->libre = false;
    cpu->pedido_desalojo=false;
    cpu->pcb_ejecutando = best_pcb;
    cpu->bloqueada_por_compactacion = false;
    cpu->esperando_respuesta_memoria = false;
    cpu->dispatch_id++;

    int dispatch_id_actual = cpu->dispatch_id;

    pthread_mutex_unlock(&mutex_lista_cpu);

    pthread_mutex_lock(&mutex_transicion);

    estadoProceso estado_desalojado = leer_estado_pcb(pcb_desalojado);

    if (estado_desalojado == EXEC) {
        log_info(logger, "## (%d) Prioridad: %d - Desalojado por cola más prioritaria por el proceso %d con prioridad %d", pcb_desalojado->pid, pcb_desalojado->prioridad_actual, best_pcb->pid, best_pcb->prioridad_actual);
        cambiar_estado_pcb(pcb_desalojado, READY);
        push_cola_ready(pcb_desalojado);
    } else if (estado_desalojado == BLOCK) {
        log_info(logger, "## (%d) Completó una syscall bloqueante mientras tenía un desalojo pendiente. Permanece en BLOCK", pcb_desalojado->pid);
    } else {
        log_warning(logger, "PID %d confirmó un desalojo pendiente encontrándose en estado %d", pcb_desalojado->pid, estado_desalojado);
    }

    cambiar_estado_pcb(best_pcb, EXEC);
    enviar_dispatch_a_cpu(cpu, best_pcb);

    pthread_mutex_unlock(&mutex_transicion);

    t_list_ready* cola;

    if (algoritmo_planificacion == CMN) {
        cola = list_get(lista_colas_ready, best_pcb->prioridad_actual);
    } else {
        cola = list_get(lista_colas_ready, 0);
    }

    if (cola != NULL && cola->algoritmo == RR) {
        t_quantum_args* args = t_quantum_args_create(cpu, dispatch_id_actual);
        pthread_t hilo_quantum;
        pthread_create(&hilo_quantum, NULL, reloj_quantum, args);
        pthread_detach(hilo_quantum);
    }
}

void desbloquear_proceso(t_pcb* pcb) {
    if (pcb == NULL) return;

    bool pasa_a_ready = false;
    bool pasa_a_susp_ready = false;

    pthread_mutex_lock(&mutex_transicion); //transicion
    pthread_mutex_lock(&mutex_block);

    if (leer_estado_pcb(pcb) == BLOCK) {
        list_remove_element(cola_block->elements, pcb);
        cambiar_estado_pcb(pcb, READY);
        pthread_cond_broadcast(&cond_cola_block);
        pasa_a_ready = true;
    } else if (leer_estado_pcb(pcb) == SUSP_BLOCK) {
        cambiar_estado_pcb(pcb, SUSP_READY);
        pasa_a_susp_ready = true;
    }

    pthread_mutex_unlock(&mutex_block);

    if (pasa_a_ready) {
        log_info(logger, "## PID:%d - Finalizó Evento y pasa a READY", pcb->pid);
        push_cola_ready(pcb);
    } else if (pasa_a_susp_ready) {
        log_info(logger, "## PID:%d - Finalizó Evento y pasa a SUSP. READY", pcb->pid);
        solicitar_desuspension_a_km();
    }
    pthread_mutex_unlock(&mutex_transicion); //transicion
}
/*void suspender_proceso(t_pcb* pcb){ //agrega el instante que fue suspendido y cambia el estado a SUSP_BLOCK
    pcb->suspended_since=current_time();
    cambiar_estado_pcb(pcb,SUSP_BLOCK);

    pthread_mutex_lock(&mutex_block);
    queue_pop(cola_block);
    pthread_mutex_unlock(&mutex_block);

    add_proceso_a_suspendidos(pcb);
    t_paquete* paquete= crear_paquete(OP_KS_KM_SUSPEND_PROCESS_REQUEST,crear_buffer());//revisar.
    agregar_a_paquete(paquete,&pcb->pid,sizeof(int));
    enviar_paquete(paquete,conexion_memoria);
}*/

void suspender_proceso(t_pcb* pcb) {
    if (pcb == NULL) return;

    pthread_mutex_lock(&mutex_block);

    if (leer_estado_pcb(pcb) != BLOCK || !list_remove_element(cola_block->elements, pcb)) {
        pthread_mutex_unlock(&mutex_block);
        return;
    }

    pcb->suspended_since = current_time();
    cambiar_estado_pcb(pcb, SUSP_BLOCK);
    pthread_cond_broadcast(&cond_cola_block);

    pthread_mutex_unlock(&mutex_block);
    //Cambia de estado a SUSP_BLOCK pero no tenemos confirmacion del KM de que lo paso al SWAP

    //add_proceso_a_suspendidos(pcb);

    t_paquete* paquete = crear_paquete(OP_KS_KM_SUSPEND_PROCESS_REQUEST, crear_buffer());
    agregar_a_paquete(paquete, &pcb->pid, sizeof(int));
    //log_info(logger, "## DEBUG: enviando SUSPEND_PROCESS_REQUEST para PID %d", pcb->pid);
    enviar_paquete(paquete, conexion_memoria);
    //log_info(logger, "## DEBUG: SUSPEND_PROCESS_REQUEST enviado para PID %d", pcb->pid);
    destruir_paquete(paquete);
}
void desuspender_proceso(t_pcb* pcb){

    pthread_mutex_lock(&mutex_procesos_susp);
    list_remove_element(lista_procesos_susp,pcb);
    pthread_mutex_unlock(&mutex_procesos_susp);
    
    cambiar_estado_pcb(pcb,READY);
    push_cola_ready(pcb);
}
void add_proceso_a_suspendidos(t_pcb* pcb){
    pthread_mutex_lock(&mutex_procesos_susp);
    list_add_sorted(lista_procesos_susp,pcb,comparador_prioridad_time_susp);//revisar, implementar comparador para que ordene segun id (ante igual ids gana el de mayor tiempo suspendido).
    pthread_mutex_unlock(&mutex_procesos_susp);
}

void terminar_proceso(t_pcb* pcb, char* motivo){
    if (pcb == NULL || leer_estado_pcb(pcb) == EXIT) {
        return;
    }
    pthread_mutex_lock(&mutex_transicion); //transicion
    estadoProceso estado_anterior = leer_estado_pcb(pcb);

    switch (estado_anterior)
    {
        case NEW:{
            pthread_mutex_lock(&mutex_new);
            list_remove_element(cola_new->elements, pcb);
            pthread_mutex_unlock(&mutex_new);
            break;
        }
        case READY:{
            remove_cola_ready(pcb);
            break;
        }
        case EXEC:{
            //nada ya que no esta en una lista.
            break;
        }
        case BLOCK:{
            pthread_mutex_lock(&mutex_block);
            list_remove_element(cola_block->elements, pcb); //Sacarlo de cola block
            pthread_cond_broadcast(&cond_cola_block);
            pthread_mutex_unlock(&mutex_block);
            break;
        }
        case SUSP_BLOCK:{
            pthread_mutex_lock(&mutex_procesos_susp);
            list_remove_element(lista_procesos_susp, pcb);
            pthread_mutex_unlock(&mutex_procesos_susp);
            break;
        }
        case SUSP_READY:{
            pthread_mutex_lock(&mutex_procesos_susp);
            list_remove_element(lista_procesos_susp, pcb);
            pthread_mutex_unlock(&mutex_procesos_susp);
            break;
        }
        default:
            break;
    }

    cambiar_estado_pcb(pcb,EXIT);
    //Liberar memoria, de los segmentos, instrucciones, etc
    pthread_mutex_lock(&mutex_exit);
    queue_push(cola_exit, pcb);
    pthread_mutex_unlock(&mutex_exit);

    pthread_mutex_unlock(&mutex_transicion); //transicion
    //log_info(logger,"## PID:%d finalizó su ejecución con motivo de : %s",pcb->pid,motivo);
    t_paquete* paquete = crear_paquete(OP_KS_KM_FINISH_PROCESS_REQUEST, crear_buffer());
    agregar_a_paquete(paquete, &pcb->pid, sizeof(int));
    enviar_paquete(paquete, conexion_memoria);
    destruir_paquete(paquete);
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

bool vencio_deadline(t_pcb* pcb)
{
    struct timespec now;
    clock_gettime(CLOCK_MONOTONIC, &now);

    uint64_t now_ms =(uint64_t)now.tv_sec * 1000 + (uint64_t)now.tv_nsec / 1000000; //convierte el tiempo actual a ms

    uint64_t blocked_ms =(uint64_t)pcb->blocked_since.tv_sec * 1000 + (uint64_t)pcb->blocked_since.tv_nsec / 1000000; //convierte tiempo bloquedo en ms
    uint64_t tiempo_bloqueado=now_ms - blocked_ms;

    return (tiempo_bloqueado >= rr_quantum);
}

struct timespec calcular_deadline(t_pcb *pcb)//retorna (blocked_since + rr_quantum) 
{
    struct timespec deadline = pcb->blocked_since;

    deadline.tv_sec += suspension_timeout / 1000;
    deadline.tv_nsec += (suspension_timeout % 1000) * 1000000L;

    if (deadline.tv_nsec >= 1000000000L)
    {
        deadline.tv_sec++;
        deadline.tv_nsec -= 1000000000L;
    }

    return deadline;
}

