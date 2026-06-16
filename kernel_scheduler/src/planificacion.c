#include "planificacion.h"
#include "kernel_scheduler.h"
#include "syscalls_io.h"


//PLANIFICADORES CORTO, MEDIANO y LARGO PLAZO

void *planificador_largo_plazo(void *arg)
{
    while (1)
    {
        sem_wait(&sem_procesos_new); // cuando hay algo en la cola new "se despierta"

        pthread_mutex_lock(&mutex_new);
        t_pcb *pcb = queue_pop(cola_new);
        pthread_mutex_unlock(&mutex_new);
        cambiar_estado_pcb(pcb, READY);
        push_cola_ready(pcb);
        

        sem_post(&sem_procesos_ready); // para el de corto plazo
    }

    return NULL;
}

//planificador solo hace de BLOCK -> SUSP. BLOCK   
//para SUSP.READY-> READY se dispara cuando se libera memoria, stick nuevo, compactacion, se debera verificar que el de mas prioridad cuenta con espacio suficiente en memoria
//no puede ir de SUSP BLOCK -> READY, no es posible segun documento.
//de SUSP BLOCK -> SUSP READY ,sucede cuando el evento que lo bloqueo se completo/termino. en ese momento se debe cambiar el estado.
void *planificador_mediano_plazo(void *arg){
    //agregar campo instante_tiempo_block para calcular si vencio.
   while (1){
        pthread_mutex_lock(&mutex_block);

        while (queue_is_empty(cola_block)){ //
            pthread_cond_wait(&cond_blocked,&mutex_block);
        }

        t_pcb* pcb = queue_peek(cola_block);

        if (tiempo_bloqueado_proceso(pcb)>=rr_quantum)
        {
            pcb_a_suspender = queue_pop(cola_block);

            pthread_mutex_unlock(&mutex_block);

            cambiar_estado_pcb(pcb,SUSP_BLOCK);

            continue;
        }

        struct timespec deadline =calcular_deadline(pcb);

        int rc = pthread_cond_timedwait( &cond_blocked,&mutex_block,&deadline);

        if (rc == ETIMEDOUT)//se desperto por tiempo vencido.
        {
            pcb_a_suspender=queue_pop(cola_block);
            pthread_mutex_unlock(&mutex_block);
            suspender_proceso(pcb);
            continue;
        }

        pthread_mutex_unlock(&mutex_block);

    }
    
}

void *planificador_corto_plazo(void *arg)
{
    //READY->EXEC
    while (1)
    {
        sem_wait(&sem_cpus_libres);
        sem_wait(&sem_procesos_ready); // Espera que una CPU esté disponible

        t_cpu *cpu = obtener_cpu_libre();

        if (cpu == NULL)
        {
            log_error(logger, "No se encontró CPU libre aunque sem_cpus_libres indicó disponibilidad");

            sem_post(&sem_procesos_ready);
            sem_post(&sem_cpus_libres);
            continue;
        }
        t_pcb* pcb= pop_cola_ready();
        cambiar_estado_pcb(pcb, EXEC);

        pthread_mutex_lock(&mutex_CPUs);
        cpu->pcb_ejecutando = pcb;
        cpu->dispatch_id++;
        pthread_mutex_unlock(&mutex_CPUs);

        enviar_dispatch_a_cpu(cpu, pcb);

        if (algoritmo_planificacion == RR){
            t_quantum_args* args =t_quantum_args_create(cpu, cpu->dispatch_id);
            pthread_t t_quantum;
            pthread_create(&t_quantum, NULL, reloj_quantum, args); // le paso cpu pq necesita saber el socket_interrupt y pcb que esta ejecutando
            pthread_detach(t_quantum);
        }
        if (algoritmo_planificacion == CMN){
            t_queue_ready* cola_ready_id = (t_queue_ready*)list_get(g_colas_ready,pcb->pid);//revisar validacion en caso de que el id no tenga una cola establecida.

            if (cola_ready_id->algoritmo ==RR)
            {   
                t_quantum_args* args =t_quantum_args_create(cpu, cpu->dispatch_id); //se pasa args con cpu y dispatch por que no sabemos la velocidad de creacion del hilo y en ese mommento pudo haber cambiado el dispatch
                pthread_t t_quantum;
                pthread_create(&t_quantum, NULL, reloj_quantum, args); 
                pthread_detach(t_quantum);
            }
            
        }
    
    }

    return NULL;
}

void *reloj_quantum(void *arg)
{
    t_cpu *cpu = (t_cpu *)arg;
    int dispatch_id_guardado=cpu->dispatch_id;

    usleep(rr_quantum * 1000);

    pthread_mutex_lock(&mutex_CPUs);

    if (cpu->dispatch_id != dispatch_id_guardado){ //si al vencer el tiempo CPU puedo haber hecho RUN->BLOCK->RUN. con el dispatch id verificamos
        pthread_mutex_unlock(&mutex_CPUs);
        return NULL;
    }
    
    t_pcb *pcb = cpu->pcb_ejecutando;

    if (pcb == NULL)//si al vencer el tiempo la cpu desalojo el proceso pero no tomo uno nuevo (quedando con el mismo dispatch_id)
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

   /*  if (pcb != NULL && pcb->estado == EXEC) //revisar.redundante?
    {
        // Enviar interrupción a CPU
        interrumpir_cpu_por_quantum(cpu, pcb->pid);
    } */

   // Enviar interrupción a CPU
    interrumpir_cpu_por_quantum(cpu, pcb->pid);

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
//PCB/PROCESOS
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
    // agregar_a_paquete(paquete, &(pcb->pc), sizeof(int));

    enviar_paquete(paquete, cpu->socket_dispatch);
    destruir_paquete(paquete);
}

void cambiar_estado_pcb(t_pcb *pcb, estadoProceso nuevo_estado)//ademas si es bloqueado/suspendido agrega el instante.
{
    estadoProceso anterior = pcb->estado;
    pcb->estado = nuevo_estado;

    if (nuevo_estado == BLOCK){
        clock_gettime(CLOCK_MONOTONIC, &pcb->blocked_since);
    }
    if (nuevo_estado == SUSP_BLOCK){
        clock_gettime(CLOCK_MONOTONIC, &pcb->suspended_since);
    }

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
void terminar_proceso(int pid){ //ESTADO(BLOCK,READY,EXEC) -> EXIT , el proceso termina de forma anormal. revisar si es necesario realmente.
    t_pcb* pcb=get_pcb_por_id(id);
    switch (pcb->estado)
    {
    case READY:{

        break;
    }
    case EXEC:{
        break;
    }
    case BLOCK:{

        break;
    }        
    
    default:
        break;
    }

}

void add_proceso_a_suspendidos(t_pcb* pcb){
    pthread_mutex_lock(mutex_procesos_susp);
    list_add_sorted(g_procesos_susp,pcb,)//revisar, implementar comparador para que ordene segun id (ante igual ids gana el de mayor tiempo suspendido).
    pthread_mutex_unlock(mutex_procesos_susp);
}
void desbloquear_proceso(t_pcb* pcb){ //revisar si usat mutex.
    estadoProceso estado_actual= leer_estado_pcb(pcb);

    if (pcb == NULL) {
        log_error(logger, "La IO finalizó pero no tenía PCB bloqueado asociado");
        //set_io_libre(io);
        return;
    }
    
    if (estado_actual==BLOCK)
    {
        log_info(logger, "## (%d) finalizó Evento y pasa a READY", pcb->pid);

        cambiar_estado_pcb(pcb, READY);

        push_cola_ready(pcb);
        sem_post(&sem_procesos_ready);
        return;
    }
    if (estado_actual==SUSP_BLOCK)
    {
        log_info(logger, "## (%d) finalizó Evento y pasa a SUSP_READY", pcb->pid);
        cambiar_estado_pcb(pcb,SUSP_READY);
        return;
    }
    
}
void suspender_proceso(t_pcb* pcb){
    cambiar_estado_pcb(pcb,SUSP_BLOCK);
    add_proceso_a_suspendidos(pcb);
    t_paquete* paquete= crear_paquete(OP_KS_KM_SUSP_PROCESS,crear_buffer());//revisar.
    agregar_a_paquete(paquete,pcb->pid,sizeof(int));
    enviar_paquete(paquete,conexion_memoria);
}

uint64_t tiempo_bloqueado_proceso(t_pcb* pcb){
    struct timespec now;
    clock_gettime(CLOCK_MONOTONIC, &now);

    uint64_t now_ms =(uint64_t)now.tv_sec * 1000 + (uint64_t)now.tv_nsec / 1000000; //convierte el tiempo actual a ms

    uint64_t blocked_ms =(uint64_t)pcb->blocked_since.tv_sec * 1000 + (uint64_t)pcb->blocked_since.tv_nsec / 1000000; //convierte tiempo bloquedo en ms
    uint64_t tiempo_bloqueado=now_ms - blocked_ms;

    return tiempo_bloqueado;
}
//CPU
void liberar_cpu(t_cpu *cpu)
{ // Cuando este ejecutando y vaya a EXIT, BLOCK o corte por quantum
    pthread_mutex_lock(&mutex_CPUs);

    cpu->libre = true;
    cpu->pcb_ejecutando = NULL;

    pthread_mutex_unlock(&mutex_CPUs);

    sem_post(&sem_cpus_libres);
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




//COLAS READY

void push_cola_ready(t_pcb* pcb){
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
        t_queue_ready* cola_ready =(t_queue_ready*) list_get(g_colas_ready,pcb->prioridad); //revisar. Que sucede si nos da un pid no contemplado en la lista de colas.
        pthread_mutex_lock(&cola_ready->mutex);
        queue_push(cola_ready, pcb);
        pthread_mutex_unlock(&cola_ready->mutex);
       
    }
    default:
        break;
    }
    
}

t_pcb* pop_cola_ready(void) {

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



t_quantum_args* t_quantum_args_create (t_cpu*cpu, int dispatch_id){
    t_quantum_args* arg= malloc(sizeof(t_quantum_args));
    arg->cpu=cpu;
    arg->dispatch_id=dispatch_id;
    return arg;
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



struct timespec calcular_deadline(t_pcb *pcb)
{
    struct timespec deadline = pcb->blocked_since;

    deadline.tv_sec += rr_quantum / 1000;
    deadline.tv_nsec += (rr_quantum % 1000) * 1000000L;

    if (deadline.tv_nsec >= 1000000000L)
    {
        deadline.tv_sec++;
        deadline.tv_nsec -= 1000000000L;
    }

    return deadline;
}


void* atender_syscalls(void* args)
{
    sem_wait(sem_syscalls);
    t_syscall* syscall;

    switch (syscall->syscall_code)
    {
        case SYSCALL_SLEEP:{
            t_syscall_io_sleep* pedido_io= syscall->syscall_args;
            push_pedido_cola_io(pedido_io,IO_STDIN);
            sem_post(sem_pedidos_io_sleep);
            break; 
        }
        case SYSCALL_STDIN:{
            t_syscall_io_stdin* pedido_io= syscall->syscall_args;
            push_pedido_cola_io(pedido_io,IO_STDIN);
            sem_post(sem_pedidos_io_stdin);
            break; 
        }
        case SYSCALL_STDOUT:{
            t_syscall_io_stdin* args= syscall->syscall_args;

            t_paquete *paquete = crear_paquete(OP_KS_KM_READ, crear_buffer());
            agregar_a_paquete(paquete, &args->pid, sizeof(int));
            agregar_a_paquete(paquete, &args->size_a_leer sizeof(int));
            agregar_a_paquete(paquete, &args->dir_fisica, sizeof(int));
            enviar_paquete(paquete,conexion_memoria);
            destruir_paquete(paquete);
            
            break; 
        }
            
            
        
        default:{
        break; 
        }
        
    }

}
void* atender_pedidos_io_sleep (void* args){
    while (1)
    {
        sem_wait(sem_io_libres_sleep);
        sem_wait(sem_pedidos_io_sleep);
        
        t_syscall_io_sleep* pedido_io=(t_syscall_io_sleep*)pop_pedido_cola_io(IO_SLEEP);
        t_pcb* pcb=get_pcb_por_id(pedido_io->pid);

        t_io_kernel* io_libre= get_io_libre(IO_SLEEP);
        io_libre->pcb_bloqueado=pcb;

        

        t_paquete *paquete = crear_paquete(OP_KS_IO_SLEEP, crear_buffer());
        agregar_a_paquete(paquete, &(pcb->pid), sizeof(int));
        agregar_a_paquete(paquete, pedido_io->sleep_ms, sizeof(int));
        enviar_paquete(paquete, io_libre->socket);
        destruir_paquete(paquete);
    }
    
}

void* atender_pedidos_io_stdin (void* args){
    while (1)
    {
        sem_wait(sem_io_libres_stdin);
        sem_wait(sem_pedidos_io_stdin);
        
        t_syscall_io_stdin* pedido_io=(t_syscall_io_stdin*)pop_pedido_cola_io(IO_STDIN);
        t_pcb* pcb=get_pcb_por_id(pedido_io->pid);

        t_io_kernel* io_libre= get_io_libre(IO_STDIN);
        io_libre->pcb_bloqueado=pcb;

        t_paquete *paquete = crear_paquete(OP_KS_IO_STDIN, crear_buffer());
        agregar_a_paquete(paquete, &(pcb->pid), sizeof(int));
        agregar_a_paquete(paquete, pedido_io->total_a_leer, sizeof(int));
        enviar_paquete(paquete, io_libre->socket);
        destruir_paquete(paquete);
    }
    
}

void* atender_pedidos_io_stdout (void* args){
    while (1)
    {
        sem_wait(sem_io_libres_stdout);
        sem_wait(sem_pedidos_io_stdout);
        
        t_syscall_io_stdout* pedido_io=(t_syscall_io_stdout*)pop_pedido_cola_io(IO_STDOUT);
        t_pcb* pcb=get_pcb_por_id(pedido_io->pid);

        t_io_kernel* io_libre= get_io_libre(IO_STDOUT);
        io_libre->pcb_bloqueado=pcb;

        t_paquete *paquete = crear_paquete(OP_KS_IO_STDOUT, crear_buffer());
        agregar_a_paquete(paquete, &(pcb->pid), sizeof(int));
        agregar_a_paquete(paquete, pedido_io->texto_io, string_length(pedido_io->texto_io)+1);//+1 para agregar el /0
        enviar_paquete(paquete, io_libre->socket);
        destruir_paquete(paquete);
    }
    
}