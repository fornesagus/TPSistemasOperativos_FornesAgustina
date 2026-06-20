#include "planificacion.h"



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
        //sem_post(&sem_procesos_ready); // para el de corto plazo
        
    }

    return NULL;
}

//planificador solo hace de BLOCK -> SUSP. BLOCK   
//para SUSP.READY-> READY se dispara cuando se libera memoria, stick nuevo, compactacion, se debera verificar que el de mas prioridad_actual cuenta con espacio suficiente en memoria
//no puede ir de SUSP BLOCK -> READY, no es posible segun documento.
//de SUSP BLOCK -> SUSP READY ,sucede cuando el evento que lo bloqueo se completo/termino. en ese momento se debe cambiar el estado.
void *planificador_mediano_plazo(void *arg){
   while (1){
        pthread_mutex_lock(&mutex_block);

        while (queue_is_empty(cola_block)){ //
            pthread_cond_wait(&cond_blocked,&mutex_block); //despierta solo cuando la lista cambio. En este caso se agrego uno.

        }

        t_pcb* pcb = queue_peek(cola_block);

        /* if (tiempo_bloqueado_proceso(pcb)>=suspension_timeout) //revisar. redundante.
        {
            pcb=queue_pop(cola_block);
            pthread_mutex_unlock(&mutex_block);
            suspender_proceso(pcb);
            continue;
        }
 */
        struct timespec deadline =calcular_deadline(pcb);

        int rc = pthread_cond_timedwait( &cond_blocked,&mutex_block,&deadline);
        // se despierta cuando vencio tiempo o se modifico lista bloqueados.
        // si se despierta por cambio en lista -> recalculamos deadline si no esta vacia la lista.

        if (rc == ETIMEDOUT)//se desperto por tiempo vencido.
        {
            pcb=queue_pop(cola_block);
            pthread_mutex_unlock(&mutex_block);
            suspender_proceso(pcb);
            continue;
        }
        //se desperto por cambio entonces repetimos bucle.
        pthread_mutex_unlock(&mutex_block);

    }
    
}

void manejar_desuspension (t_pcb* pcb){

}

void *planificador_corto_plazo(void *arg){
    while (1){
        sem_wait(&sem_request_st_scheduler);
        t_st_scheduler_request* request=(t_st_scheduler_request*) pop_request_st_scheduler();
        switch (request->code){
            case REPLANIFICAR:{
                t_cpu* cpu = obtener_cpu_libre();

                if (cpu == NULL)
                {
                    log_error(logger, "No se encontró CPU libre");

                    if (queue_preemption)
                    {
                        t_pcb* best_ready = get_best_ready();
                        t_cpu* worst_cpu = get_cpu_with_worst_exec();

                        if (best_ready != NULL &&
                            worst_cpu != NULL &&
                            worst_cpu->pcb_ejecutando != NULL &&
                            best_ready->prioridad_actual < worst_cpu->pcb_ejecutando->prioridad_actual)
                        {
                            remove_cola_ready(best_ready);
                            t_paquete* paquete= crear_paquete(OP_KS_CPU_INTERRUPT_PREEMTION,crear_buffer());
                            agregar_a_paquete(paquete,worst_cpu->pcb_ejecutando->pid,sizeof(int));
                            enviar_paquete(paquete,worst_cpu->socket_interrupt);
                            
                            //lo siguiente se hara cuando el proceso confirme bloqueo;
                          
                        }
                    }

                    continue;
                }

                t_pcb* pcb = pop_cola_ready();

                if (pcb == NULL) continue;

                cambiar_estado_pcb(pcb, EXEC);

                pthread_mutex_lock(&mutex_CPUs);
                cpu->pcb_ejecutando = pcb;
                cpu->dispatch_id++;
                pthread_mutex_unlock(&mutex_CPUs);

                enviar_dispatch_a_cpu(cpu, pcb);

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
                
                break;
            }
            case BLOCK_PROCESS:{//unico motivo son las syscalls
                t_pcb pcb=(t_pcb*) request->arg;
                bloquear_proceso(pcb);
                liberar_cpu(pcb->cpu);
                break;
            }
            case UNBLOCK_PROCESS:{
                t_pcb pcb=(t_pcb*) request->arg;
                desbloquear_proceso(pcb);
                break;
            }
            case PREEMTION:{
                t_cpu* worst_cpu=(t_cpu*) list_get (request->arg,0);
                int pid_best_ready=(t_cpu*) list_get (request->arg,1);
                
                t_pcb* pcb_best_ready= get_pcb_por_id(pid_best_ready);
                if(worst_cpu->pcb_ejecutando !=NULL){//paraa interrupciones consecutivas esto creo que lo arregla
                    interrumpir_proceso(worst_cpu->pcb_ejecutando);//internamente hace push y tira evento replanificar.
                }
                
                //no marcamos como libre y cambia de proceso.
                enviar_dispatch_a_cpu(worst_cpu, pcb_best_ready);//envia mensaje 
                worst_cpu->pcb_ejecutando=pcb_best_ready;
                cambiar_estado_pcb(pcb_best_ready,EXEC);
                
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

                
                break;
            }
            case INTERRUPTION_COMPACTATION_CONFIRMED:{
                t_cpu* cpu=(t_cpu*) request->arg;
                if(cpu->pcb_ejecutando!=NULL){
                    interrumpir_proceso(cpu->pcb_ejecutando);
                    cpu->pcb_ejecutando=NULL
                }
                cpu->libre=false;
                int cantidad_cpus_bloqueadas=0;
                for (int i = 0; i < list_size(cpus_conectadas); i++)
                {   
                    t_cpu* cpu = (t_cpu*)list_get(cpus_conectadas,i);
                    if ( !(cpu->libre) && cpu->pcb_ejecutando==NULL )
                    {
                        cantidad_cpus_bloqueadas++;
                    }
                    
                }
                if(cantidad_cpus_bloqueadas == list_size(cpus_conectadas)){
                    enviar_cod_op(OP_KS_KM_COMPACT_MEMORY_READY);
                }
                //no liberamos la cpu
                break;
            }
            case COMPACTATION_FINISH:{
                for (int i = 0; i < list_size(cpus_conectadas); i++)
                {
                    t_cpu* cpu =list_get(cpus_conectadas,i);
                    liberar_cpu(cpu);
                    
                }  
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



void bloquear_proceso(t_pcb* pcb){//EXEC->BLOCK. push a cola_block. signal(cond_cola_block)
    //enviar_cod_op(pcb->cpu->socket_interrupt,OP_KS_CPU_INTERRUP);
    pcb->blocked_since=current_time();
    //liberar_cpu(pcb->cpu);//mover fuera, hacia el st_cheduler para que este decida si debe liberar o no la cpu
    cambiar_estado_pcb(pcb,BLOCK);
    pthread_mutex_lock(m);
    queue_push(cola_block,pcb);
    pthread_mutex_lock(mutex_block);
    
    pthread_cond_signal(&cond_cola_block);//indicamos cambio en la cola para el planificador de mediano plazo.//revisar posible fuga de señales
}
void interrumpir_proceso(t_pcb* pcb){//EXEC->READY
    //enviar_cod_op(pcb->cpu->socket_interrupt,OP_KS_CPU_INTERRUP);
    //liberar_cpu(pcb->cpu);
    cambiar_estado_pcb(pcb,READY);
    push_cola_ready(pcb);
    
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

//CPU
void liberar_cpu(t_cpu *cpu)//Cambia estado y pcb. sem_post(sem_cpus_libres).
{
    //revisar, deberia ademas disparar el evento replanificacion para el st_cheduler.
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
            t_list_ready* lista_ready=list_get(lista_colas_ready,0);
            pthread_mutex_lock(&lista_ready->mutex);
            list_add(lista_ready, pcb);
            pthread_mutex_unlock(&lista_ready->mutex); 
            break;
        }
        case CMN: {
            t_list_ready* lista_ready =(t_list_ready*) list_get(lista_colas_ready,pcb->prioridad_actual); //revisar. Que sucede si nos da un pid no contemplado en la lista de colas.
            pthread_mutex_lock(&lista_ready->mutex);
            list_add(lista_ready, pcb);
            pthread_mutex_unlock(&lista_ready->mutex);
        }
        default:
            break;
        }
    //sem_post(sem_procesos_ready);
    t_st_scheduler_request* request= t_st_scheduler_request_create (REPLANIFICAR,NULL);
    push_cola_st_scheduler(request);


    
}

t_pcb* pop_cola_ready(void) {

    int cantidad_colas = list_size(lista_colas_ready);

    for (int i = 0; i < cantidad_colas; i++) {

        t_list_ready* lista_ready =
            list_get(lista_colas_ready, i);

        pthread_mutex_lock(&lista_ready->mutex);

        if (!list_is_empty(lista_ready->lista)) {

            //t_pcb* pcb = queue_pop(cola_ready->cola);
            t_pcb* pcb = list_remove(lista_ready->lista,0);

            pthread_mutex_unlock(&lista_ready->mutex);

            return pcb;
        }

        pthread_mutex_unlock(&lista_ready->mutex);
    }

    return NULL;
        

        
}
void remove_cola_ready(t_pcb* pcb){//remueve el pcb de la cola ready (funciona para CMN)
    for (int i = 0; i < list_size(lista_colas_ready); i++)
    {
        t_list_ready* cola_ready= list_get(lista_colas_ready,0);
        
        if(list_remove_element(cola_ready->lista,pcb);){
            return;
        }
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

t_list_ready* t_queue_ready_create(t_algoritmo_planificacion algoritmo) {

    t_list_ready* cola = malloc(sizeof(t_list_ready));

    cola->list = list_create();
    cola->algoritmo = algoritmo;

    pthread_mutex_init(&cola->mutex, NULL);

    return cola;
}

void inicializar_colas_ready(char** algoritmos_cmn) {

    lista_colas_ready = list_create();
    switch (algoritmo_planificacion)
    {
        case FIFO:{
            t_list_ready* lista_ready =t_queue_ready_create(FIFO);
            list_add(lista_colas_ready, lista_ready);
        }
        case RR: {
            t_list_ready* lista_ready =t_queue_ready_create(RR);
            list_add(lista_colas_ready, lista_ready);
            break;
        }
        case CMN:{
            for(int i = 0; algoritmos_cmn[i] != NULL; i++) {

                t_algoritmo_planificacion algoritmo =
                    algoritmo_from_string(algoritmos_cmn[i]);

                t_list_ready* lista_ready =
                    t_queue_ready_create(algoritmo);

                list_add(lista_colas_ready, lista_ready);
            }
            break;
        }
    }
    
}

t_quantum_args* t_quantum_args_create (t_cpu*cpu, int dispatch_id){
    t_quantum_args* arg= malloc(sizeof(t_quantum_args));
    arg->cpu=cpu;
    arg->dispatch_id=dispatch_id;
    return arg;
}

//TIEMPO/CLOCK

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


//Funciones IO

void* atender_pedidos_io_sleep (void* args){
    while (1)
    {
        sem_wait(sem_io_libres_sleep);
        sem_wait(sem_pedidos_io_sleep);
        
        t_syscall* syscall = (t_syscall*)pop_pedido_cola_io(IO_SLEEP);
        t_syscall_sleep_args* args= (t_syscall_sleep_args*)syscall->syscall_args;
        t_io_kernel* io_libre = get_io_libre(IO_SLEEP);
        t_pcb* pcb=get_pcb_por_id(args->pid);
        io_libre->pcb_bloqueado = pcb;

        t_paquete *paquete = crear_paquete(OP_KS_IO_SLEEP, crear_buffer());
        agregar_a_paquete(paquete, &(args->pid), sizeof(int));
        agregar_a_paquete(paquete, &(args->sleep_ms), sizeof(int));
        enviar_paquete(paquete, io_libre->socket);
        destruir_paquete(paquete);
        
    }
    
}

void* atender_pedidos_io_stdin (void* args){
    while (1)
    {
        sem_wait(sem_io_libres_stdin);
        sem_wait(sem_pedidos_io_stdin);
        
        t_syscall* syscall = (t_syscall*)pop_pedido_cola_io(IO_STDIN);
        t_syscall_stdin_args* args= (t_syscall_stdin_args*)syscall->syscall_args;
        t_io_kernel* io_libre = get_io_libre(IO_STDIN);
        t_pcb* pcb=get_pcb_por_id(args->pid);
        io_libre->pcb_bloqueado = pcb;

        t_paquete *paquete = crear_paquete(OP_KS_IO_STDIN, crear_buffer());
        agregar_a_paquete(paquete, &(args->pid), sizeof(int));
        agregar_a_paquete(paquete, &(args->size), sizeof(int));
        agregar_a_paquete(paquete, &(args->dir_fisica), sizeof(int));
        enviar_paquete(paquete, io_libre->socket);
        destruir_paquete(paquete);
    }
    
}

void* atender_pedidos_io_stdout (void* args){
    while (1)
    {
        sem_wait(sem_io_libres_stdout);
        sem_wait(sem_pedidos_io_stdout);
        
        t_syscall* syscall = (t_syscall*)pop_pedido_cola_io(IO_STDOUT);
        t_syscall_stdout_args* args=(t_syscall_stdout_args*)syscall->syscall_args;
        t_io_kernel* io_libre = get_io_libre(IO_STDOUT);
        t_pcb* pcb=get_pcb_por_id(args->pid);
        io_libre->pcb_bloqueado = pcb;

        t_paquete *paquete = crear_paquete(OP_KS_IO_STDOUT, crear_buffer());
        agregar_a_paquete(paquete, &(args->pid), sizeof(int));
        agregar_a_paquete(paquete, &(args->texto_a_mostrar), sizeof(int));
        enviar_paquete(paquete, io_libre->socket);
        destruir_paquete(paquete);
    }
    
}

t_io_kernel* get_io_libre(tipo_io_KS tipo) { //devuelve puntero a un io_libre marcandolo como ocupado, si no hay libre devuelve null.
    pthread_mutex_lock(&mutex_IOs);

    for (int i = 0; i < list_size(ios_conectadas); i++) {
        t_io_kernel *io = list_get(ios_conectadas, i);

        if (io->tipo == tipo && io->libre) {
            io->libre=false; 
            //set_io_ocupada(io)
            pthread_mutex_unlock(&mutex_IOs);
            return io;
        }
    }

    pthread_mutex_unlock(&mutex_IOs);
    return NULL;
}

void set_io_libre (t_io_kernel* io){ //marca io como libre. Hace sem_post del semaforo correspondiente;

    pthread_mutex_lock(mutex_IOs);//revisar.pregunatar uso de mutex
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
        sem_post(sem_io_libres_stdout);
        break;
    }
    default:
        break;
    }

    return;
}

void push_pedido_cola_io (void* pedido_io, tipo_io_KS tipo_io){// hace push y sem_post correspondiente.
    switch (tipo_io) {
        case IO_SLEEP:{
            pthread_mutex_lock(cola_pedidos_io_sleep->mutex);
            queue_push(cola_pedidos_io_sleep->queue,pedido_io);
            pthread_mutex_unlock(cola_pedidos_io_sleep->mutex);
            sem_post(cola_pedidos_io_sleep);
            
            break; 
        }
        case IO_STDIN:{
            pthread_mutex_lock(cola_pedidos_io_sleep->mutex);
            queue_push(cola_pedidos_io_stdin->queue, pedido_io);
            pthread_mutex_unlock(cola_pedidos_io_sleep->mutex);
            sem_post(cola_pedidos_io_stdin);
            break;
        }
        case IO_STDOUT:{
            pthread_mutex_lock(cola_pedidos_io_sleep->mutex);
            queue_push(cola_pedidos_io_stdout->queue, pedido_io);
            pthread_mutex_unlock(cola_pedidos_io_sleep->mutex);
            sem_post(cola_pedidos_io_stdout);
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

//OTROS
bool comparador_prioridad_time_susp(void* a, void* b)//ordena segun prioridad, si empatan gana el que menor instante de suspendido(mayor tiempo)
{
    t_pcb* pcb_a =(t_pcb*)a;
    t_pcb* pcb_b = (t_pcb*)b;

    if (pcb_a->prioridad_original != pcb_b->prioridad_original)
    {
        return pcb_a->prioridad_original < pcb_b->prioridad_original;
    }

    if (pcb_a->suspended_since.tv_sec != pcb_b->suspended_since.tv_sec)
    {
        return pcb_a->suspended_since.tv_sec <
               pcb_b->suspended_since.tv_sec;
    }

    return pcb_a->suspended_since.tv_nsec <
           pcb_b->suspended_since.tv_nsec;
}


t_pcb* get_best_ready(void){
    int cantidad_colas = list_size(lista_colas_ready);

    // CASO 1: CMN (multinivel)
    if (algoritmo_de_planificacion == CMN)
    {
        for (int i = 0; i < cantidad_colas; i++)
        {
            t_list_ready* lista_ready = list_get(lista_colas_ready, i);

            pthread_mutex_lock(&lista_ready->mutex);

            if (!list_is_empty(lista_ready->lista))
            {
                t_pcb* pcb = list_get(lista_ready->lista, 0);
                pthread_mutex_unlock(&lista_ready->mutex);
                return pcb;
            }

            pthread_mutex_unlock(&lista_ready->mutex);
        }

        return NULL;
    }

    // CASO 2: NO CMN → todo en la primera cola
    t_list_ready* lista_ready = list_get(lista_colas_ready, 0);

    pthread_mutex_lock(&lista_ready->mutex);

    if (list_is_empty(lista_ready->lista))
    {
        pthread_mutex_unlock(&lista_ready->mutex);
        return NULL;
    }

    t_pcb* best = list_get(lista_ready->lista, 0);

    for (int i = 1; i < list_size(lista_ready->lista); i++)
    {
        t_pcb* pcb = list_get(lista_ready->lista, i);

        if (pcb->prioridad_actual < best->prioridad_actual)
        {
            best = pcb;
        }
    }

    pthread_mutex_unlock(&lista_ready->mutex);

    return best;
}

t_cpu* get_cpu_with_worst_exec()
{
    t_cpu* worst_cpu = NULL;

    for (int i = 0; i < list_size(cpus_conectadas); i++)
    {
        t_cpu* cpu = list_get(cpus_conectadas, i);

        if (cpu->pcb_ejecutando == NULL)
            continue;

        if (worst_cpu == NULL ||
            cpu->pcb_ejecutando->prioridad_actual > worst_cpu->pcb_ejecutando->prioridad_actual)
        {
            worst_cpu = cpu;
        }
    }

    return worst_cpu;
}

// SCHEDULER REQUEST
t_st_scheduler_request* t_st_scheduler_request_create(int code, void* arg ){
    t_st_scheduler_request* request= malloc(t_st_scheduler_request);
    request->code=code ;
    request->arg=arg ;
}

t_st_scheduler_request* pop_cola_st_scheduler(){
    t_st_scheduler_request* request;
    pthread_mutex_lock(mutex_cola_pedidos_st_scheduler);
    request=queue_pop(cola_pedidos_st_scheduler);
    pthread_mutex_unlock(mutex_cola_pedidos_st_scheduler);
    return request;

}
void push_cola_st_scheduler(t_st_scheduler_request* request){
    t_st_scheduler_request* request;
    pthread_mutex_lock(mutex_cola_pedidos_st_scheduler);
    queue_push(cola_pedidos_st_scheduler, request);
    pthread_mutex_unlock(mutex_cola_pedidos_st_scheduler);

}

void manejar_compactacion (){
    //agregar_semaforo para impedir nuevos cpus?
    pthread_mutex_lock(mutex_CPUs);
    int cant_cpus_conectadas= list_size(cpus_conectadas)
    pthread_mutex_unlock(mutex_CPUs);
    for (int i = 0; i < cant_cpus_conectadas; i++)
    {
        t_cpu* cpu =list_get(cpus_conectadas,i);
        if(cpu->libre || cpu->pcb_ejecutando != NULL){
            enviar_cod_op(OP_KS_CPU_INTERRUPT_COMPACTATION)//decidir cual usar.
        }
        
    }   
    pthread_mutex_lock(mutex_compactacion_finalizada);//lo despierta cuando de KM llega OP_KM_KS_COMPACTACION_DONE.
    for (int i = 0; i < list_size(cpus_conectadas); i++)
    {
        t_cpu* cpu =list_get(cpus_conectadas,i);
        liberar_cpu(cpu);
        
    }  

}