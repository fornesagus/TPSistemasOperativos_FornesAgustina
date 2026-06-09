#include "planificacion.h"
#include "kernel_scheduler.h"

int generar_pid()
{
    return contador_pid++;
}

t_pcb *crear_pcb(char *path, int prioridad)
{
    t_pcb *pcb = malloc(sizeof(t_pcb));

    pcb->pid = generar_pid();
    pcb->pc = 0;
    pcb->prioridad = prioridad;
    pcb->estado = NEW;
    pcb->path = strdup(path); // Duplicamos el string para que tenga su propia memoria
    return pcb;
}

void liberar_cpu(t_cpu *cpu)
{ // Cuando este ejecutando y vaya a EXIT, BLOCK o corte por quantum
    pthread_mutex_lock(&mutex_CPUs);

    cpu->libre = true;
    cpu->pcb_ejecutando = NULL;

    pthread_mutex_unlock(&mutex_CPUs);

    sem_post(&sem_cpus_libres);
}

void enviar_dispatch_a_cpu(t_cpu *cpu, t_pcb *pcb)
{
    t_paquete *paquete = crear_paquete(OP_KS_CPU_DISPATCH, crear_buffer());

    agregar_a_paquete(paquete, &(pcb->pid), sizeof(int));
    // agregar_a_paquete(paquete, &(pcb->pc), sizeof(int));

    enviar_paquete(paquete, cpu->socket_dispatch);
    destruir_paquete(paquete);
}

void cambiar_estado(t_pcb *pcb, estadoProceso nuevo_estado)
{
    estadoProceso anterior = pcb->estado;
    pcb->estado = nuevo_estado;

    log_info(logger,
             "## (%d) Pasa del estado %s al estado %s",
             pcb->pid,
             estado_a_string(anterior),
             estado_a_string(nuevo_estado));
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

t_cpu *obtener_cpu_libre()
{
    pthread_mutex_lock(&mutex_CPUs);

    for (int i = 0; i < list_size(cpus_conectadas); i++)
    {
        t_cpu *cpu = list_get(cpus_conectadas, i);

        if (cpu->libre)
        {
            cpu->libre = false;
            pthread_mutex_unlock(&mutex_CPUs);
            return cpu;
        }
    }

    pthread_mutex_unlock(&mutex_CPUs);
    return NULL;
}

void avisar_creacion_proceso_a_memoria(t_pcb *pcb)
{
    t_paquete *paquete = crear_paquete(OP_KS_KM_NEW_PROCESS, crear_buffer());

    agregar_a_paquete(paquete, &(pcb->pid), sizeof(int));

    // +1 para mandar también el '\0' del string
    agregar_a_paquete(paquete, pcb->path, strlen(pcb->path) + 1);

    enviar_paquete(paquete, conexion_memoria);
    destruir_paquete(paquete);

    log_debug(logger, "Se informó a Kernel Memory la creación del PID %d con path %s",
              pcb->pid,
              pcb->path);
}

// Planificacion LARGO Y CORTO PLAZO
void *planificador_largo_plazo(void *arg)
{
    while (1)
    {
        sem_wait(&sem_procesos_new); // cuando hay algo en la cola new "se despierta"

        pthread_mutex_lock(&mutex_new);
        t_pcb *pcb = queue_pop(cola_new);
        pthread_mutex_unlock(&mutex_new);

        push_proceso_a_ready(pcb);
        cambiar_estado(pcb, READY);


        sem_post(&sem_procesos_ready); // para el de corto plazo
    }

    return NULL;
}

void *planificador_corto_plazo(void *arg)
{
    while (1)
    {
        sem_wait(&sem_cpus_libres);
        sem_wait(&sem_procesos_ready); // Espera que una CPU esté disponible

        pthread_mutex_lock(&mutex_ready);
        t_pcb *pcb = queue_pop(cola_ready);
        pthread_mutex_unlock(&mutex_ready);

        t_cpu *cpu = obtener_cpu_libre();

        if (cpu == NULL)
        {
            log_error(logger, "No se encontró CPU libre aunque sem_cpus_libres indicó disponibilidad");

            pthread_mutex_lock(&mutex_ready);
            queue_push(cola_ready, pcb);
            pthread_mutex_unlock(&mutex_ready);

            sem_post(&sem_procesos_ready);
            sem_post(&sem_cpus_libres);
            continue;
        }

        cambiar_estado(pcb, EXEC);

        cpu->pcb_ejecutando = pcb;

        enviar_dispatch_a_cpu(cpu, pcb);

        if (strcmp(algoritmo_planificacion, "RR") == 0)
        {
            pthread_t t_quantum;
            pthread_create(&t_quantum, NULL, reloj_quantum, cpu); // le paso cpu pq necesita saber el socket_interrupt y pcb que esta ejecutando
            pthread_detach(t_quantum);
        }
    }

    return NULL;
}

void *reloj_quantum(void *arg)
{
    t_cpu *cpu = (t_cpu *)arg;

    usleep(rr_quantum * 1000);

    pthread_mutex_lock(&mutex_CPUs);

    t_pcb *pcb = cpu->pcb_ejecutando;

    if (pcb == NULL)
    {
        log_debug(logger, "RR: venció quantum en CPU %d, pero la CPU ya no tiene PCB ejecutando", cpu->id_cpu);
        pthread_mutex_unlock(&mutex_CPUs);
        return NULL;
    }

    if (pcb->estado != EXEC)
    {
        log_debug(logger, "RR: venció quantum para PID %d, pero ya no está en EXEC", pcb->pid);
        pthread_mutex_unlock(&mutex_CPUs);
        return NULL;
    }

    if (pcb != NULL && pcb->estado == EXEC)
    {
        // Enviar interrupción a CPU
        interrumpir_cpu_por_quantum(cpu, pcb->pid);
    }

    pthread_mutex_unlock(&mutex_CPUs);
    return NULL;
}

void interrumpir_cpu_por_quantum(t_cpu *cpu, int pid)
{
    t_paquete *paquete = crear_paquete(OP_KS_CPU_INTERRUPT_CLOCK, crear_buffer());

    agregar_a_paquete(paquete, &pid, sizeof(int));

    enviar_paquete(paquete, cpu->socket_interrupt);
    destruir_paquete(paquete);
}


void push_proceso_cola_ready(t_pcb* pcb){
    switch (algoritmo_planificacion)
    {
    case FIFO: //igual logica que RR entonces no hay break ni nada ;
    case RR: {
        pthread_mutex_lock(&mutex_ready);
        queue_push(cola_ready, pcb);
        pthread_mutex_unlock(&mutex_ready);
        
        break;
    }
    case CMN: {
        t_queue_ready* cola_ready =(t_queue_ready*) list_get(g_colas_ready,pcb->prioridad);
        pthread_mutex_lock(&cola_ready->mutex);
        queue_push(cola_ready, pcb);
        pthread_mutex_unlock(&cola_ready->mutex);
       
    }
    default:
        break;
    }
    
}

t_pcb* pop_proceso_de_cola_ready(void) {

    switch (algoritmo_planificacion) {

        case FIFO:
        case RR: {

            pthread_mutex_lock(&mutex_ready);

            t_pcb* pcb = queue_pop(cola_ready);

            pthread_mutex_unlock(&mutex_ready);

            return pcb;
        }

        case CMN: {

            int cantidad_colas = list_size(g_colas_ready);

            for (int i = 0; i < cantidad_colas; i++) {

                t_queue_ready* cola_ready =
                    list_get(g_colas_ready, i);

                pthread_mutex_lock(&cola_ready->mutex);

                if (!queue_is_empty(cola_ready->cola)) {

                    t_pcb* pcb = queue_pop(cola_ready->cola);

                    pthread_mutex_unlock(&cola_ready->mutex);

                    return pcb;
                }

                pthread_mutex_unlock(&cola_ready->mutex);
            }

            return NULL;
        }

        default:
            return NULL;
    }
}

t_algoritmo_planificacion algoritmo_from_string(const char* str) {

    if(strcmp(str, "FIFO") == 0)
        return FIFO;
    if(strcmp(str, "RR") == 0)
        return RR;
    if(strcmp(str, "CMN") == 0)
        return CMN;

    return FIFO; // o valor de error
}

t_queue_ready* t_queue_ready_create(t_algoritmo_planificacion algoritmo) {

    t_queue_ready* cola = malloc(sizeof(t_queue_ready));

    cola->queue = queue_create();
    cola->algoritmo = algoritmo;

    pthread_mutex_init(&cola->mutex, NULL);

    return cola;
}

void inicializar_colas_ready(const char** algoritmos_cmn) {

    g_colas_ready = list_create();

    for(int i = 0; algoritmos_cmn[i] != NULL; i++) {

        t_algoritmo_planificacion algoritmo =
            algoritmo_from_string(algoritmos_cmn[i]);

        t_queue_ready* cola =
            t_queue_ready_create(algoritmo);

        list_add(g_colas_ready, cola);
    }
}

t_pcb* get_pcb_por_id(int id){
    dictionary_get(g_pcb_table,id);
}

void register_pcb(t_pcb* pcb){
    dictionary_put(g_pcb_table,pcb->pid,pcb);
}