#include "planificacion.h"
#include "kernel_scheduler.h"
#include <stdlib.h>
#include <string.h>



//PLANIFICADORES CORTO, MEDIANO y LARGO PLAZO

void *planificador_largo_plazo(void *arg)
{
    while (1)
    {
        sem_wait(&sem_procesos_new); // cuando hay algo en la cola new "se despierta"
        
        pthread_mutex_lock(&mutex_transicion);
        pthread_mutex_lock(&mutex_new);
        t_pcb *pcb = queue_pop(cola_new);
        log_info(logger, "LT_SCHEDULER: PID: %dobtenido de COLA_NEW", pcb->pid);
        pthread_mutex_unlock(&mutex_new);
        cambiar_estado_pcb(pcb, READY);
        push_cola_ready(pcb);
        pthread_mutex_unlock(&mutex_transicion);
        
    }

    return NULL;
}

//planificador solo hace de BLOCK -> SUSP. BLOCK   
//para SUSP.READY-> READY se dispara cuando se libera memoria, stick nuevo, compactacion, se debera verificar que el de mas prioridad_actual cuenta con espacio suficiente en memoria
//no puede ir de SUSP BLOCK -> READY, no es posible segun documento.
//de SUSP BLOCK -> SUSP READY ,sucede cuando el evento que lo bloqueo se completo/termino. en ese momento se debe cambiar el estado.
//No hay fuga de señales si cada vez que se quiera modificar la cola bloqueados se usa el mutex.
void *planificador_mediano_plazo(void *arg){
   while (1){
        pthread_mutex_lock(&mutex_block);

        while (queue_is_empty(cola_block)){ //
            pthread_cond_wait(&cond_cola_block,&mutex_block); //despierta solo cuando la lista cambio. En este caso se agrego uno.

        }
        t_pcb* pcb = queue_peek(cola_block);
        struct timespec deadline =calcular_deadline(pcb);

        int rc = pthread_cond_timedwait( &cond_cola_block,&mutex_block,&deadline);
        // se despierta cuando vencio tiempo o se modifico lista bloqueados.
        // si se despierta por cambio en lista -> recalculamos deadline si no esta vacia la lista.

        if (rc == ETIMEDOUT)//se desperto por tiempo vencido.
        {
             // Verificamos que el proceso siga siendo el primero.
            
            if (!queue_is_empty(cola_block) &&
                queue_peek(cola_block) == pcb) {
                pthread_mutex_unlock(&mutex_block);
                pthread_mutex_lock(&mutex_transicion);
                suspender_proceso(pcb);
                pthread_mutex_unlock(&mutex_transicion);
            } else {
                pthread_mutex_unlock(&mutex_block);
            }

            continue;
        
        }
        //se desperto por cambio entonces repetimos bucle.
        pthread_mutex_unlock(&mutex_block);

    }
    
}


void *planificador_corto_plazo(void *arg){
    while (1){
        sem_wait(&sem_pedidos_replanificar_st);
        log_info(logger, "ST_SCHEDULER: pedido Replanificar");
        pthread_mutex_lock(&mutex_st_scheduler);


        t_pcb* pcb = peak_cola_ready();
        if (pcb == NULL) {
            pthread_mutex_unlock(&mutex_st_scheduler);
            log_info(logger, "ST_SCHEDULER:No hay procesos en READY para planificar");
            continue;
        }
        //log_info(logger, "ST_SCHEDULER: <PID: %d > obtenido de COLA_READY", pcb->pid); se hace en peak_cola_ready()
        t_cpu* cpu = obtener_cpu_libre(pcb->cpu_preferida);
        if (cpu == NULL)
        {
            log_info(logger, "ST_SCHEDULER: No se encontró CPU libre");

            if (algoritmo_planificacion == CMN && queue_preemption) //Solo CMN les importa la prioridad del proceso
            {
                t_pcb* best_ready = get_best_ready();
                t_cpu* worst_cpu = get_cpu_with_worst_exec();

                bool puede_desalojar = false;

                if(best_ready != NULL && worst_cpu != NULL) {
                    puede_desalojar = 
                        best_ready->cpu_preferida == NULL ||
                        best_ready->cpu_preferida == worst_cpu;
                }

                if (best_ready != NULL &&
                    worst_cpu != NULL &&
                    worst_cpu->pcb_ejecutando != NULL &&
                    best_ready->prioridad_actual < worst_cpu->pcb_ejecutando->prioridad_actual && puede_desalojar)
                {
                    log_info(logger, "ST_SCHEDULER: Desalojando proceso <PID: %d> de CPU <ID: %d> para dar lugar a proceso <PID: %d>",
                             worst_cpu->pcb_ejecutando->pid,
                             worst_cpu->id_cpu,
                             best_ready->pid);


                   pthread_mutex_lock(&mutex_lista_cpu);

                   worst_cpu->pedido_desalojo=true;
                   bool esperando_memoria = worst_cpu->esperando_respuesta_memoria;

                   pthread_mutex_unlock(&mutex_lista_cpu);

                    if (esperando_memoria) {
                        /*
                        La CPU ya devolvió el contexto por MEM_ALLOC/MEM_FREE.
                        Está esperando un nuevo dispatch.
                        
                        No se le envía una interrupción porque no está ejecutando
                        el ciclo de instrucciones.
                        
                        Tampoco se quita best_ready de READY todavía.
                        resolver_syscall_no_bloqueante() completará el desalojo
                        cuando Kernel Memory responda.
                        */
                        log_info(
                            logger,
                            "ST_SCHEDULER: PID %d espera respuesta de memoria. "
                            "El desalojo por PID %d queda pendiente",
                            worst_cpu->pcb_ejecutando->pid,
                            best_ready->pid
                        );
                    } else {
                        /*
                        Caso normal: la CPU está ejecutando instrucciones.
                        El PID prioritario se saca de READY y se informa a CPU
                        mediante la interrupción.
                        */
                        remove_cola_ready(best_ready);

                        t_paquete* paquete= crear_paquete(OP_KS_CPU_INTERRUPT_PREEMPTION,crear_buffer());
                        agregar_a_paquete(paquete, &best_ready->pid, sizeof(int)); //PID que debería entrar después.
                        enviar_paquete(paquete,worst_cpu->socket_interrupt); //es el PID que se está desalojando.
                        destruir_paquete(paquete);
                        log_info(logger, "ST_SCHEDULER: Interrumpiendo PID %d (prioridad %d) en CPU %d",
                                    worst_cpu->pcb_ejecutando->pid,
                                    worst_cpu->pcb_ejecutando->prioridad_actual,
                                    worst_cpu->id_cpu);

                    }
                   
                    /*
                    * En el caso normal lo libera la confirmación de CPU.
                    * En el caso de espera de memoria lo libera
                    * resolver_syscall_no_bloqueante().
                    */

                    sem_wait(&sem_desalojo);
                }
            }
            pthread_mutex_unlock(&mutex_st_scheduler);
           
            continue;
        }
        pthread_mutex_lock(&mutex_transicion);//transicion inicio
        pcb = pop_cola_ready();
        if (pcb == NULL) {
            pthread_mutex_unlock(&mutex_st_scheduler);
            log_info(logger, "ST_SCHEDULER:No hay procesos en READY para planificar");
            continue;
        }
        pcb->cpu_preferida = NULL;
        cambiar_estado_pcb(pcb, EXEC);
        pthread_mutex_unlock(&mutex_transicion);//transicion fin

        int dispatch_id_actual;

        pthread_mutex_lock(&mutex_lista_cpu);
        cpu->pcb_ejecutando = pcb;
        cpu->dispatch_id++;
        dispatch_id_actual = cpu->dispatch_id;      // capturado en la misma sección crítica
        pthread_mutex_unlock(&mutex_lista_cpu);

        enviar_dispatch_a_cpu(cpu, pcb);

        log_info(logger, "ST_SCHEDULER: DISPATCH PID: %d hacia CPU: %d", pcb->pid, cpu->id_cpu);

        // Verificar si corresponde RR
        t_list_ready* cola;
        if (algoritmo_planificacion != CMN)
        {
            cola = list_get(lista_colas_ready,0);
        }
        else{
             cola = list_get(lista_colas_ready, pcb->prioridad_actual);
        }
            
        if (cola != NULL && cola->algoritmo == RR)
        {
            t_quantum_args* args = t_quantum_args_create(cpu, cpu->dispatch_id);

            pthread_t t;
            pthread_create(&t, NULL, reloj_quantum, args);
            pthread_detach(t);
        }
        pthread_mutex_unlock(&mutex_st_scheduler);
    }
    return NULL;
}

void* reloj_quantum(void* arg)
{
    t_quantum_args* args = (t_quantum_args*)arg;
    t_cpu* cpu = args->cpu;
    int dispatch_id_guardado = args->dispatch_id;

    log_info(logger, "RR: Iniciando reloj de quantum para CPU %d con dispatch_id %d", cpu->id_cpu, dispatch_id_guardado);

    usleep(rr_quantum * 1000);

    pthread_mutex_lock(&mutex_lista_cpu);

    // Si cambió el dispatch_id, esta CPU ya está ejecutando otro proceso.
    if (cpu->dispatch_id != dispatch_id_guardado || cpu->pcb_ejecutando == NULL) {
        pthread_mutex_unlock(&mutex_lista_cpu);
        free(args);
        return NULL;
    }

    int pid_interrumpido = cpu->pcb_ejecutando->pid;

    
    log_info(logger, "RR: Quantum vencido para PID %d en CPU %d", pid_interrumpido, cpu->id_cpu);
    if(!cpu->pedido_desalojo) {
        t_paquete* paquete = crear_paquete(OP_KS_CPU_INTERRUPT_QUANTUM, crear_buffer());
        agregar_a_paquete(paquete, &pid_interrumpido, sizeof(int));
        enviar_paquete(paquete, cpu->socket_interrupt);
        destruir_paquete(paquete);
    }
    pthread_mutex_unlock(&mutex_lista_cpu);

    free(args);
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

    log_info(logger, "Se informó a Kernel Memory la creación del PID: %d con path: %s",
              pcb->pid,
              pcb->path);
}

//CPU
void enviar_dispatch_a_cpu(t_cpu *cpu, t_pcb *pcb)
{
    t_paquete *paquete = crear_paquete(OP_KS_CPU_DISPATCH, crear_buffer());
    agregar_a_paquete(paquete, &(pcb->pid), sizeof(int));
    enviar_paquete(paquete, cpu->socket_dispatch);
    destruir_paquete(paquete);
    log_info(logger, "ST_SCHEDULER: Se envió dispatch a CPU %d para ejecutar PID %d", cpu->id_cpu, pcb->pid);
}

void resolver_syscall_no_bloqueante(t_cpu* cpu) {
    if(cpu == NULL) {
        return;
    }

    pthread_mutex_lock(&mutex_lista_cpu);

    t_pcb* pcb_actual = cpu->pcb_ejecutando;
    bool hay_desalojo_pendiente = cpu->pedido_desalojo;

    pthread_mutex_unlock(&mutex_lista_cpu);

    if(pcb_actual == NULL) {
        log_error(logger, "CPU %d no tiene un proceso ejecutandose despues de una syscall no bloqueante", cpu->id_cpu);
        return;
    }

    /*
     * Caso especial:
     * mientras esperaba MEM_ALLOC/MEM_FREE apareció
     * un proceso más prioritario.
     */
    
    if(hay_desalojo_pendiente) {
        log_info(logger, "ST_SCHEDULER: PID %d terminó syscall con un desalojo pendiente en CPU %d", pcb_actual->pid, cpu->id_cpu);
        t_pcb* mejor_ready = get_best_ready();

        if (mejor_ready == NULL) {
            log_warning(logger, "CPU %d tenía un desalojo pendiente, pero no hay procesos en READY", cpu->id_cpu);

            pthread_mutex_lock(&mutex_lista_cpu);
            cpu->pedido_desalojo = false;
            pthread_mutex_unlock(&mutex_lista_cpu);

            enviar_dispatch_a_cpu(cpu, pcb_actual);
            sem_post(&sem_desalojo);
            return;
        }

        if (mejor_ready->prioridad_actual >= pcb_actual->prioridad_actual) {
            log_info(logger, "ST_SCHEDULER: Ya no existe un proceso más prioritario que PID %d", pcb_actual->pid);

            pthread_mutex_lock(&mutex_lista_cpu);
            cpu->pedido_desalojo = false;
            pthread_mutex_unlock(&mutex_lista_cpu);

            enviar_dispatch_a_cpu(cpu, pcb_actual);
            sem_post(&sem_desalojo);
            return;
        }

        remove_cola_ready(mejor_ready);
        desalojar_proceso(mejor_ready, cpu);
        sem_post(&sem_desalojo);
        return;
    }

    t_pcb* mejor_ready = NULL;  
    

    if(algoritmo_planificacion == CMN && queue_preemption) {
        mejor_ready = get_best_ready();
    }

    bool hay_mayor_prioridad = mejor_ready != NULL && 
                               mejor_ready->prioridad_actual < pcb_actual->prioridad_actual;

    if(hay_mayor_prioridad) {
        interrumpir_cpu(cpu);
        return;
    }
    // No aparecio una prioridad superior. El proceso continua en EXEC y conserva el quantum actual

    enviar_dispatch_a_cpu(cpu, pcb_actual);

    log_info(logger, "ST_SCHEDULER: PID %d continúa en CPU %d después de syscall no bloqueante", pcb_actual->pid,cpu->id_cpu);
}

t_cpu* get_cpu_por_pid(int pid) {
    t_cpu* cpu_encontrada = NULL;

    pthread_mutex_lock(&mutex_lista_cpu);

    for (int i = 0; i < list_size(cpus_conectadas); i++) {
        t_cpu* cpu = list_get(cpus_conectadas, i);
        
        //Antes de leer el PID debe comprobar si esa cpu no tiene ningun proceso en ejecución
        if (cpu->pcb_ejecutando != NULL && cpu->pcb_ejecutando->pid == pid) {
            cpu_encontrada = cpu;
            break;
        }
    }

    pthread_mutex_unlock(&mutex_lista_cpu);

    return cpu_encontrada;
}

//Marca CPU como libre y pcb_ejecutando = NULL. sem_post(sem_cpus_libres y sem_pedidos_replanificar_st).
void liberar_cpu(t_cpu* cpu) {
    if (cpu == NULL) {
        return;
    }

    bool fue_liberada = false;

    pthread_mutex_lock(&mutex_lista_cpu);

    if (!cpu->pedido_desalojo) {
        cpu->libre = true;
        cpu->pcb_ejecutando = NULL;
        fue_liberada = true;
    }

    cpu->bloqueada_por_compactacion = false;
    cpu->esperando_respuesta_memoria = false;
    cpu->dispatch_id++;

    pthread_mutex_unlock(&mutex_lista_cpu);

    if (fue_liberada) {
        log_info(logger,"CPU:%d liberada", cpu->id_cpu);

        sem_post(&sem_cpus_libres);
        sem_post(&sem_pedidos_replanificar_st);
    } else {
        log_info(logger, "CPU:%d no se libera todavía porque tiene un desalojo pendiente", cpu->id_cpu);
    }
}

void liberar_cpu_por_finalizacion(t_cpu* cpu){
    if (cpu == NULL) {
        return;
    }

    pthread_mutex_lock(&mutex_lista_cpu);

    bool habia_desalojo_pendiente = cpu->pedido_desalojo;

    /*
     Como el proceso terminó, no puede seguir
     asociado a la CPU.
     */

    cpu->libre = true;
    cpu->pcb_ejecutando = NULL;
    cpu->bloqueada_por_compactacion = false;
    cpu->esperando_respuesta_memoria = false;
    cpu->dispatch_id++;

    /*
     No limpiamos pedido_desalojo.
     Si estaba activo, la confirmación de la CPU todavía tiene que cerrar ese desalojo.
     */

    pthread_mutex_unlock(&mutex_lista_cpu);

    log_info(logger, "CPU:%d liberada por finalización de proceso", cpu->id_cpu);

    /*
     Si no había desalojo pendiente,
     se informa normalmente que hay una CPU libre.
     
     Si había desalojo pendiente, 
     no se publican estos semáforos todavía porque el planificador ya está esperando sem_desalojo.
     */
    if (!habia_desalojo_pendiente) {
        sem_post(&sem_cpus_libres);
        sem_post(&sem_pedidos_replanificar_st);
    }
}

void bloquear_cpu(t_cpu* cpu) {
    pthread_mutex_lock(&mutex_lista_cpu);

    t_pcb* pcb_desalojado = cpu->pcb_ejecutando;

    cpu->libre = false;
    cpu->pcb_ejecutando = NULL;
    cpu->bloqueada_por_compactacion = true;
    cpu->dispatch_id++;

    pthread_mutex_unlock(&mutex_lista_cpu);

    if (pcb_desalojado != NULL) {
        pthread_mutex_lock(&mutex_transicion); //transicion inicio
        cambiar_estado_pcb(pcb_desalojado, READY);
        push_cola_ready_al_inicio(pcb_desalojado);
        pthread_mutex_unlock(&mutex_transicion);// transicion fin
    }
}

/*void interrumpir_cpu(t_cpu* cpu){ //similiar a interrumpir_proceso().

    t_pcb* pcb=cpu->pcb_ejecutando;
    if (pcb!=NULL)
    {
        cambiar_estado_pcb(pcb,READY);
        push_cola_ready(pcb);
    }
    liberar_cpu(cpu);
}*/ //Antes hacia dos sem_post, dentro de las funciones que llama. Lo que generaba un doble incremento en dispatch_id

void interrumpir_cpu(t_cpu* cpu) {
    pthread_mutex_lock(&mutex_lista_cpu);
    t_pcb* pcb = cpu->pcb_ejecutando;
    if(!cpu->pedido_desalojo){
        cpu->libre = true;
        cpu->pcb_ejecutando = NULL;
    }
    
    cpu->bloqueada_por_compactacion = false;
    cpu->esperando_respuesta_memoria = false;
    cpu->dispatch_id++;
    pthread_mutex_unlock(&mutex_lista_cpu);

    if (pcb != NULL) {
        pthread_mutex_lock(&mutex_transicion); //transicion
        cambiar_estado_pcb(pcb, READY);
        push_cola_ready(pcb);
        pthread_mutex_unlock(&mutex_transicion); //transicion
    } else {
        sem_post(&sem_pedidos_replanificar_st);
    }

    log_info(logger, "CPU:%d liberada", cpu->id_cpu);
    sem_post(&sem_cpus_libres);
}

t_cpu *obtener_cpu_libre(t_cpu *cpu_buscada) //si se envia NULL entonces busca la primer CPU libre.
{
    pthread_mutex_lock(&mutex_lista_cpu);

    // Si se pidió una CPU específica, intentar usar esa.
    if (cpu_buscada != NULL)
    {
        if (cpu_buscada->libre)
        {
            cpu_buscada->libre = false;
            pthread_mutex_unlock(&mutex_lista_cpu);
            return cpu_buscada;
        }

        pthread_mutex_unlock(&mutex_lista_cpu);
        return NULL;
    }

    // Si no se pidió ninguna, buscar la primera libre.
    for (int i = 0; i < list_size(cpus_conectadas); i++)
    {
        t_cpu *cpu = list_get(cpus_conectadas, i);

        if (cpu->libre)
        {
            cpu->libre = false;
            pthread_mutex_unlock(&mutex_lista_cpu);
            return cpu;
        }
    }

    pthread_mutex_unlock(&mutex_lista_cpu);
    return NULL;
}

//COLAS READY

void push_cola_ready_al_inicio(t_pcb* pcb) {
    t_list_ready* lista_ready = NULL;

    if (algoritmo_planificacion == CMN) {
        t_list_ready* peor_cola = list_get(lista_colas_ready, list_size(lista_colas_ready) - 1);

        if (pcb->prioridad_actual < 0 || pcb->prioridad_actual > peor_cola->prioridad) {
            lista_ready = peor_cola;
        } else {
            lista_ready = list_get(lista_colas_ready, pcb->prioridad_actual);
        }
    } else {
        lista_ready = list_get(lista_colas_ready, 0);
    }

    pthread_mutex_lock(&mutex_cola_ready);
    list_add_in_index(lista_ready->lista, 0, pcb);
    pthread_mutex_unlock(&mutex_cola_ready);

    log_info(logger, "## PID: %d agregado al INICIO de COLA_READY: %d - %s", pcb->pid, lista_ready->prioridad, algoritmo_a_string(lista_ready->algoritmo));
}

void push_cola_ready(t_pcb* pcb){
    switch (algoritmo_planificacion)
    {
        case FIFO: //igual logica que RR entonces no hay break ni nada ;
        case RR: {
            t_list_ready* lista_ready=list_get(lista_colas_ready,0);
            pthread_mutex_lock(&mutex_cola_ready);
            list_add(lista_ready->lista, pcb);
            pthread_mutex_unlock(&mutex_cola_ready); 
            break;
        }
        case CMN: {
            t_list_ready* lista_ready;
            t_list_ready* worst_cola_ready = (t_list_ready*)list_get(lista_colas_ready,list_size(lista_colas_ready)-1) ;
            if (pcb->prioridad_actual < 0 || pcb->prioridad_actual > worst_cola_ready->prioridad) {
                log_warning(logger, "PID %d tiene prioridad_actual %d fuera de rango para CMN. Se agregará a COLA READY: %d - %s .",
                    pcb->pid, 
                    pcb->prioridad_actual,
                    worst_cola_ready->prioridad,
                    algoritmo_a_string(worst_cola_ready->algoritmo)
                );
                lista_ready=worst_cola_ready;
            }
            else{
                lista_ready =(t_list_ready*) list_get(lista_colas_ready,pcb->prioridad_actual); //revisar. Que sucede si nos da un pid no contemplado en la lista de colas.
            }  
            
            pthread_mutex_lock(&mutex_cola_ready);
            list_add(lista_ready->lista, pcb);
            pthread_mutex_unlock(&mutex_cola_ready);
            log_info(logger, "## PID: %d agregado a COLA_READY: %d - %s", pcb->pid, lista_ready->prioridad, algoritmo_a_string(lista_ready->algoritmo));
            break;
        }
        default:
            break;
        }
    
    sem_post(&sem_pedidos_replanificar_st);



    
}

t_pcb* pop_cola_ready(void) {

    int cantidad_colas = list_size(lista_colas_ready);

    for (int i = 0; i < cantidad_colas; i++) {

        t_list_ready* lista_ready =
            list_get(lista_colas_ready, i);

        pthread_mutex_lock(&mutex_cola_ready);

        if (!list_is_empty(lista_ready->lista)) {

            //t_pcb* pcb = queue_pop(cola_ready->cola);
            t_pcb* pcb = list_remove(lista_ready->lista,0);

            pthread_mutex_unlock(&mutex_cola_ready);

            return pcb;
        }

        pthread_mutex_unlock(&mutex_cola_ready);
    }

    return NULL;
        

        
}

t_pcb* peak_cola_ready(void) {

    int cantidad_colas = list_size(lista_colas_ready);

    for (int i = 0; i < cantidad_colas; i++) {

        t_list_ready* lista_ready =
            list_get(lista_colas_ready, i);

        pthread_mutex_lock(&mutex_cola_ready);

        if (!list_is_empty(lista_ready->lista)) {

            //t_pcb* pcb = queue_pop(cola_ready->cola);
            t_pcb* pcb = list_get(lista_ready->lista,0);

            pthread_mutex_unlock(&mutex_cola_ready);
            log_info(logger, "ST_SCHEDULER: PID: %d obtenido de COLA_READY %d - %s ", pcb->pid,i, algoritmo_a_string(lista_ready->algoritmo));
            return pcb;
        }

        pthread_mutex_unlock(&mutex_cola_ready);
    }

    return NULL;
}

bool remove_cola_ready(t_pcb* pcb){//remueve el pcb de la cola ready (funciona para CMN)
    for (int i = 0; i < list_size(lista_colas_ready); i++)
    {
        t_list_ready* cola_ready= list_get(lista_colas_ready,i);
        pthread_mutex_lock(&mutex_cola_ready);
        
        if(list_remove_element(cola_ready->lista,pcb)){
            log_info(logger, "ST_SCHEDULER: <PID: %d > removido de COLA_READY < %d - %s >", pcb->pid,i, algoritmo_a_string(cola_ready->algoritmo));
            pthread_mutex_unlock(&mutex_cola_ready);
            return true;
        }
        pthread_mutex_unlock(&mutex_cola_ready);
    }
    
    return false;
}

t_algoritmo_planificacion string_a_algoritmo(const char* str) {

    if(strcmp(str, "FIFO") == 0)
        return FIFO;
    if(strcmp(str, "RR") == 0)
        return RR;
    if(strcmp(str, "CMN") == 0)
        return CMN;

    return FIFO; // o valor de error
}

char* algoritmo_a_string(t_algoritmo_planificacion algoritmo) {
    switch (algoritmo) {
        case FIFO:
            return "FIFO";
        case RR:
            return "RR";
        case CMN:
            return "CMN";
        default:
            return "Desconocido";
    }
}


t_list_ready* t_queue_ready_create(t_algoritmo_planificacion algoritmo, int prioridad) {

    t_list_ready* cola = malloc(sizeof(t_list_ready));

    cola->lista = list_create();
    cola->algoritmo = algoritmo;
    cola->prioridad=prioridad;

    return cola;
}

void inicializar_colas_ready(char** algoritmos_cmn) {

    lista_colas_ready = list_create();
    switch (algoritmo_planificacion)
    {
        case FIFO:{
            t_list_ready* lista_ready =t_queue_ready_create(FIFO,0);
            list_add(lista_colas_ready, lista_ready);
            log_info(logger, "Se inicializó la cola READY con algoritmo FIFO");
            break;
        }
        case RR: {
            t_list_ready* lista_ready =t_queue_ready_create(RR,0);
            list_add(lista_colas_ready, lista_ready);
            log_info(logger, "Se inicializó la cola READY con algoritmo RR");
            break;
        }
        case CMN:{
            for(int i = 0; algoritmos_cmn[i] != NULL; i++) {

                t_algoritmo_planificacion algoritmo =
                    string_a_algoritmo(algoritmos_cmn[i]);

                t_list_ready* lista_ready =
                    t_queue_ready_create(algoritmo,i);

                list_add(lista_colas_ready, lista_ready);
                log_info(logger, "Se inicializó la cola READY %d con algoritmo %s", i, algoritmos_cmn[i]);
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

//Funciones IO

void* atender_pedidos_io_sleep (void* args){
    while (1)
    {
        sem_wait(&sem_io_libres_sleep);
        sem_wait(&sem_pedidos_io_sleep);
        t_io_kernel* io_libre = get_io_libre(IO_SLEEP);
        if(io_libre==NULL){
            log_error(logger,"No hay IO_SLEEP libre para atender pedidos");
            sem_post(&sem_pedidos_io_sleep);
            continue;
        }
        t_syscall* syscall = (t_syscall*)pop_pedido_cola_io(IO_SLEEP);
        if (syscall == NULL) {
            log_error(logger, "pop_pedido_cola_io devolvió NULL para IO_SLEEP");
            continue;
        }
        t_paquete *paquete = crear_paquete(OP_KS_IO_SLEEP, crear_buffer());
        agregar_a_paquete(paquete, &(syscall->pid), sizeof(int));
        agregar_a_paquete(paquete, &(syscall->args_io_sleep.sleep_ms), sizeof(int));
        enviar_paquete(paquete, io_libre->socket);
        destruir_paquete(paquete);
        log_info(logger,"Se envió pedido de sleep a IO_SLEEP para PID: %d",syscall->pid);
        
    }
    
}

void* atender_pedidos_io_stdin (void* args){
    while (1)
    {
        sem_wait(&sem_io_libres_stdin);
        sem_wait(&sem_pedidos_io_stdin);
        t_io_kernel* io_libre = get_io_libre(IO_STDIN);
        if(io_libre==NULL){
            log_error(logger,"No hay IO_STDIN libre para atender pedidos");
            sem_post(&sem_pedidos_io_stdin);
            continue;
        }
        t_syscall* syscall = (t_syscall*)pop_pedido_cola_io(IO_STDIN);
        if (syscall == NULL) {
            log_error(logger, "pop_pedido_cola_io devolvió NULL para IO_STDIN");
            continue;
        }

        t_paquete *paquete = crear_paquete(OP_KS_IO_STDIN, crear_buffer());
        agregar_a_paquete(paquete, &(syscall->pid), sizeof(int));
        agregar_a_paquete(paquete, &(syscall->args_io_stdin.size_a_leer), sizeof(int));
        enviar_paquete(paquete, io_libre->socket);
        destruir_paquete(paquete);
        log_info(logger,"Se envió pedido de lectura STDIN a IO_STDIN para PID: %d",syscall->pid);
    }
    
}

void* atender_pedidos_io_stdout(void* args) {
    while (1) {
        sem_wait(&sem_io_libres_stdout);
        sem_wait(&sem_pedidos_io_stdout);
        t_io_kernel* io_libre = get_io_libre(IO_STDOUT);

        if (io_libre == NULL) {
            log_error(logger, "No hay IO_STDOUT libre para atender pedidos");
            sem_post(&sem_pedidos_io_stdout);
            continue;
        }
        t_syscall* syscall = (t_syscall*)pop_pedido_cola_io(IO_STDOUT);
        if (syscall == NULL) {
            log_error(logger, "pop_pedido_cola_io devolvió NULL para IO_STDOUT");
            continue;
        }

        t_paquete* paquete = crear_paquete(OP_KS_IO_STDOUT, crear_buffer());
        agregar_a_paquete(paquete, &syscall->pid,sizeof(int));
        agregar_a_paquete(paquete, syscall->args_io_stdout.datos_a_mostrar, string_length(syscall->args_io_stdout.datos_a_mostrar));
        agregar_a_paquete(paquete,&syscall->args_io_stdout.size_a_leer,sizeof(int));
        enviar_paquete(paquete, io_libre->socket);
        destruir_paquete(paquete);

        log_info(logger, "Se envió pedido STDOUT a IO para PID: %d",syscall->pid);
    }

    return NULL;
}

t_io_kernel* get_io_libre(tipo_io_KS tipo) { //devuelve puntero a un io_libre marcandolo como ocupado, si no hay libre devuelve null.
    pthread_mutex_lock(&mutex_lista_io);

    for (int i = 0; i < list_size(ios_conectadas); i++) {
        t_io_kernel *io = list_get(ios_conectadas, i);

        if (io->tipo == tipo && io->libre) {
            io->libre=false; 
            //set_io_ocupada(io)
            pthread_mutex_unlock(&mutex_lista_io);
            return io;
        }
    }

    pthread_mutex_unlock(&mutex_lista_io);
    return NULL;
}

void set_io_libre (t_io_kernel* io){ //marca io como libre. Hace sem_post del semaforo correspondiente;

    pthread_mutex_lock(&mutex_lista_io);//revisar.pregunatar uso de mutex
    io->pcb_bloqueado = NULL;
    io->libre=true;
    pthread_mutex_unlock(&mutex_lista_io);

    switch (io->tipo)
    {
    case IO_SLEEP:{
        sem_post(&sem_io_libres_sleep);
        break;
    }
    case IO_STDIN:{
        sem_post(&sem_io_libres_stdin);
        break;
    }
    case IO_STDOUT:{
        sem_post(&sem_io_libres_stdout);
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
            pthread_mutex_lock(&m_cola_pedidos_io_sleep);
            queue_push(cola_pedidos_io_sleep,pedido_io);
            pthread_mutex_unlock(&m_cola_pedidos_io_sleep);
            sem_post(&sem_pedidos_io_sleep);
            
            break; 
        }
        case IO_STDIN:{
            pthread_mutex_lock(&m_cola_pedidos_io_stdin);
            queue_push(cola_pedidos_io_stdin, pedido_io);
            pthread_mutex_unlock(&m_cola_pedidos_io_stdin);
            sem_post(&sem_pedidos_io_stdin);
            break;
        }
        case IO_STDOUT:{
            pthread_mutex_lock(&m_cola_pedidos_io_stdout);
            queue_push(cola_pedidos_io_stdout, pedido_io);
            pthread_mutex_unlock(&m_cola_pedidos_io_stdout);
            sem_post(&sem_pedidos_io_stdout);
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
            pthread_mutex_lock(&m_cola_pedidos_io_sleep);
            if (!queue_is_empty(cola_pedidos_io_sleep))
            {   
                pedido_io= queue_pop(cola_pedidos_io_sleep);
            }
            pthread_mutex_unlock(&m_cola_pedidos_io_sleep);
            
            break; 
        }
        case IO_STDIN:{
            pthread_mutex_lock(&m_cola_pedidos_io_stdin);
            if (!queue_is_empty(cola_pedidos_io_stdin))
            {   
                pedido_io= queue_pop(cola_pedidos_io_stdin);
            }
            
            pthread_mutex_unlock(&m_cola_pedidos_io_stdin);
            break;
        }
        case IO_STDOUT:{
            pthread_mutex_lock(&m_cola_pedidos_io_stdout);
            if (!queue_is_empty(cola_pedidos_io_stdout))
            {   
                pedido_io= queue_pop(cola_pedidos_io_stdout);
        
            }
            
            pthread_mutex_unlock(&m_cola_pedidos_io_stdout);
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
    if (algoritmo_planificacion == CMN)
    {
        for (int i = 0; i < cantidad_colas; i++)
        {
            t_list_ready* lista_ready = list_get(lista_colas_ready, i);

            pthread_mutex_lock(&mutex_cola_ready);

            if (!list_is_empty(lista_ready->lista))
            {
                t_pcb* pcb = list_get(lista_ready->lista, 0);
                pthread_mutex_unlock(&mutex_cola_ready);
                return pcb;
            }

            pthread_mutex_unlock(&mutex_cola_ready);
        }

        return NULL;
    }

    // CASO 2: NO CMN → todo en la primera cola
    t_list_ready* lista_ready = list_get(lista_colas_ready, 0);

    pthread_mutex_lock(&mutex_cola_ready);

    if (list_is_empty(lista_ready->lista))
    {
        pthread_mutex_unlock(&mutex_cola_ready);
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

    pthread_mutex_unlock(&mutex_cola_ready);

    return best;
}

t_cpu* get_cpu_with_worst_exec(void)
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

void solicitar_desuspension_a_km(void) {
    //Busca desuspender SOLO los que estan en SUSP_READY
    t_pcb* pcb = NULL;

    pthread_mutex_lock(&mutex_procesos_susp);

    for (int i = 0; i < list_size(lista_procesos_susp); i++) {
        t_pcb* candidato = list_get(lista_procesos_susp, i);

        if (leer_estado_pcb(candidato) == SUSP_READY && !candidato->desuspension_en_curso) {
            pcb = candidato;
            pcb->desuspension_en_curso = true;
            break;
        }
    }

    pthread_mutex_unlock(&mutex_procesos_susp);

    if (pcb == NULL) return;

    log_info(logger, "ST_SCHEDULER: Solicitando desuspensión a Kernel Memory para PID %d", pcb->pid);

    t_paquete* paquete = crear_paquete(OP_KS_KM_UNSUSPEND_PROCESS_REQUEST, crear_buffer());
    agregar_a_paquete(paquete, &pcb->pid, sizeof(int));
    enviar_paquete(paquete, conexion_memoria);
    destruir_paquete(paquete);
}
void manejar_compactacion() {
    pthread_mutex_lock(&mutex_st_scheduler);

    pthread_mutex_lock(&mutex_lista_cpu);
    t_list* cpus_conectadas_cpy = list_duplicate(cpus_conectadas);
    pthread_mutex_unlock(&mutex_lista_cpu);

    int cantidad_cpus_a_esperar = 0;

    for (int i = 0; i < list_size(cpus_conectadas_cpy); i++) {
        t_cpu* cpu = list_get(cpus_conectadas_cpy, i);

        pthread_mutex_lock(&mutex_lista_cpu);

        t_pcb* pcb = cpu->pcb_ejecutando;
        bool esperando_memoria = cpu->esperando_respuesta_memoria;

        pthread_mutex_unlock(&mutex_lista_cpu);

        if (pcb == NULL) {
            continue;
        }

        if (esperando_memoria) {
            /*
             La CPU ya devolvió el contexto por MEM_ALLOC/MEM_FREE.
             Está esperando un nuevo dispatch, así que no puede responder
             una interrupción de compactación.
             
             La desalojamos directamente desde Scheduler.
             */
            log_info(logger,"PID %d desalojado directamente por compactación mientras esperaba memoria",pcb->pid);

            bloquear_cpu(cpu);

            pthread_mutex_lock(&mutex_lista_cpu);
            cpu->esperando_respuesta_memoria = false;
            pthread_mutex_unlock(&mutex_lista_cpu);

        } else {
            /*
             La CPU sí está ejecutando instrucciones.
             Le enviamos interrupción y esperamos su confirmación.
             */
            cantidad_cpus_a_esperar++;

            enviar_cod_op(
                cpu->socket_interrupt,
                OP_KS_CPU_INTERRUPT_COMPACTATION
            );
        }
    }

    list_destroy(cpus_conectadas_cpy);

    /*
     Esperamos solamente a las CPU que realmente recibieron
     una interrupción.
     */
    for (int i = 0; i < cantidad_cpus_a_esperar; i++) {
        sem_wait(&sem_cpus_desalojadas);
    }
    log_info(logger, "## Inicio de compactación");
    enviar_cod_op(conexion_memoria, OP_KS_KM_COMPACTATION_READY);
}

void blue_screen(){
    log_info(logger,"Corrupcion de Memoria - Blue Screen Death");
    pthread_mutex_lock(&mutex_pcb_table);
    t_list* lista_procesos= dictionary_elements(pcb_table);
    pthread_mutex_lock(&mutex_pcb_table);
    for (int i = 0; i < list_size(lista_procesos); i++)
    {
        t_pcb* pcb= (t_pcb*)list_get(lista_procesos,i);
        terminar_proceso(pcb,"Corrupcion de memoria");
        
    }
    



    
}