#include "conexiones_modulos.h"
#include "kernel_scheduler.h"
#include "planificacion.h"
#include "syscalls.h"
#include "mutex_KS.h"

static bool confirmacion_corresponde_a_cpu(t_cpu* cpu, int pid_desalojado);
static void resolver_desalojo_normal(t_cpu* cpu, t_pcb* pcb_best);
static void resolver_desalojo_despues_de_exit(t_cpu* cpu, int pid_desalojado, t_pcb* pcb_best);
static void manejar_confirmacion_desalojo(t_cpu* cpu, int pid_desalojado, int pid_best);
static void continuar_despues_de_memoria(t_pcb* pcb);

// Atender CPU
void *atender_cpu(void *arg)
{
    int socket_cpu = *(int *)arg;
    free(arg);
    t_cpu* cpu=malloc(sizeof(t_cpu));
    cpu->id_cpu = -1;
    while (1)
    {
        int cod_op = recibir_cod_op(socket_cpu);

        if (cod_op == -1)
        {
            log_info(logger, "CPU ID: %d Desconectada abruptamente", cpu->id_cpu);
            return NULL;
        }
        else if (cod_op == 0)
        {
            log_info(logger, "CPU ID: %d Desconectada normalmente", cpu->id_cpu);
            return NULL;
        }
 
        
        // Poner respuestas de CPU
        switch (cod_op) //importante. Cada syscall implica pasar el proceso a estado BLOCK.
        {
            //IDENTIFICACION DE CPU
            case OP_CPU_KS_CPU_ID_SEND: {
                t_list* paquete_data=recibir_paquete(socket_cpu);
                int id_cpu=*(int*)list_get(paquete_data,0);
                cpu->id_cpu=id_cpu;
                cpu->socket_dispatch = socket_cpu;
                cpu->socket_interrupt = socket_cpu;
                cpu->libre = true;
                cpu->pcb_ejecutando = NULL;
                cpu->dispatch_id = 0;
                cpu->pedido_desalojo=false;
                cpu->esperando_respuesta_memoria = false;
                //contador_cpu++;
                
                pthread_mutex_lock(&mutex_lista_cpu);
                list_add(cpus_conectadas, cpu);
                pthread_mutex_unlock(&mutex_lista_cpu);
                //log_obligatorio_2
                log_info(logger, "## CPU: %d Conectada", cpu->id_cpu);
                sem_post(&sem_cpus_libres);
                sem_post(&sem_pedidos_replanificar_st);

                list_destroy_and_destroy_elements(paquete_data, free);
                break;
            }
            //PEDIDOS DE SYSCALLS
            
            case OP_CPU_KS_MUTEX_CREATE_REQUEST:{
                manejar_mutex_create(cpu);
                break;
            }
            case OP_CPU_KS_MUTEX_LOCK_REQUEST:{
                manejar_mutex_lock(cpu);
                break;
            }
            case OP_CPU_KS_MUTEX_UNLOCK_REQUEST:{
                manejar_mutex_unlock(cpu);
                break;
            }
            case OP_CPU_KS_MEM_ALLOC_REQUEST:{
                manejar_mem_alloc(cpu);

                break;
            } 
            case OP_CPU_KS_MEM_FREE_REQUEST:{
                manejar_mem_free(cpu);

                break;
            }
            case OP_CPU_KS_SLEEP_REQUEST:{
                manejar_sleep(cpu);
                break;
            }
            case OP_CPU_KS_STDOUT_REQUEST:{
                manejar_stdout(cpu);
                break;
            }
            case OP_CPU_KS_STDIN_REQUEST:{
                manejar_stdin(cpu);
                break;
            }
            
            case OP_CPU_KS_EXIT_REQUEST:{
                manejar_exit(cpu);
                break;
            }

            case OP_CPU_KS_INIT_PROC_REQUEST:{
                manejar_init_proc(cpu);
                break;
            }
            
            
            //CONFIRMACIONES DE INTERRUPCIONES
    
            case OP_CPU_KS_INTERRUPT_QUANTUM: {
                t_list* paquete_data = recibir_paquete(socket_cpu);
                int pid_confirmado = *(int*)list_get(paquete_data, 0);

                if (cpu->pcb_ejecutando == NULL || cpu->pcb_ejecutando->pid != pid_confirmado) {
                    log_warning(logger, "Se ignoró una confirmación de quantum vencida para PID %d en CPU %d", pid_confirmado, cpu->id_cpu);
                    list_destroy_and_destroy_elements(paquete_data, free);
                    break;
                }

                log_info(logger, "## (%d) - Desalojado por fin de quantum", pid_confirmado);
                interrumpir_cpu(cpu); //mueve de Exec a ready, agrega el pcb y libera cpu

                list_destroy_and_destroy_elements(paquete_data, free);
                break;
            }

            case OP_CPU_KS_SEG_FAULT: {
                t_list* paquete_data = recibir_paquete(socket_cpu);
                int pid = *(int*)list_get(paquete_data, 0);

                if (cpu->pcb_ejecutando == NULL || cpu->pcb_ejecutando->pid != pid) {
                    log_warning(logger, "Se ignoró SEG_FAULT del PID %d porque no coincide con el proceso ejecutado en CPU %d", pid, cpu->id_cpu);
                    list_destroy_and_destroy_elements(paquete_data, free);
                    break;
                }

                log_info(logger, "## (%d) finalizó su ejecución con motivo de SEG_FAULT", pid);
                terminar_proceso(cpu->pcb_ejecutando,"Segmentation Fault cpu");
                liberar_cpu(cpu);

                list_destroy_and_destroy_elements(paquete_data, free);
                break;
            }

            //cuando la CPU confirma que atendió una interrupción por llegada de un proceso más prioritario.
            case OP_CPU_KS_INTERRUPT_PREEMPTION: {
                t_list* paquete_data = recibir_paquete(socket_cpu);

                if (paquete_data == NULL || list_size(paquete_data) < 2) {
                    log_error(logger, "Confirmación de desalojo recibida con datos incompletos");

                    if (paquete_data != NULL) list_destroy_and_destroy_elements(paquete_data, free);
                    break;
                }

                int pid_desalojado = *(int*)list_get(paquete_data, 0);
                int pid_best = *(int*)list_get(paquete_data, 1);

                manejar_confirmacion_desalojo(cpu, pid_desalojado, pid_best);

                list_destroy_and_destroy_elements(paquete_data, free);
                break;
            }    

            /*case OP_CPU_KS_INTERRUPT_COMPACTATION:{
                t_list* paquete_data = recibir_paquete(socket_cpu);
                int pid =*(int*)list_get(paquete_data, 0);

                bloquear_cpu(cpu);
                pthread_mutex_lock(&mutex_lista_cpu);
                for (int i = 0; i < list_size(cpus_conectadas); i++)
                {
                    t_cpu* cpu=list_get(cpus_conectadas,i);
                    if (cpu->pcb_ejecutando != NULL)
                    {
                        pthread_mutex_unlock(&mutex_lista_cpu);
                        break;
                    }
                    
                }
                pthread_mutex_unlock(&mutex_enviar_compact_ready);
                pthread_mutex_unlock(&mutex_lista_cpu);

                break;
            }*/
            case OP_CPU_KS_INTERRUPT_COMPACTATION:{
                t_list* paquete_data = recibir_paquete(socket_cpu);
                list_destroy_and_destroy_elements(paquete_data, free);

                bloquear_cpu(cpu);
                // Avisa a manejar_compactacion() que esta CPU ya fue desalojada.
                // manejar_compactacion() hace un sem_wait por cada CPU que interrumpió y espera este post.
                sem_post(&sem_cpus_desalojadas);
                
                break;
            }
            default:{
                log_error(logger, "Opcode no reconocido desde CPU: %d", cod_op);
                break;
            }
        }
    }
    
    close(socket_cpu);
    return NULL;
}


//ATENDER IO
void *atender_io(void *arg)
{
    int socket_io = *(int *)arg;
    free(arg);

    t_io_kernel *io = malloc(sizeof(t_io_kernel));//revisar. talvez un create?
    io->socket = socket_io;
    io->libre = true;
    io->pcb_bloqueado = NULL;
    io->tipo = -1; // Inicializamos el tipo como inválido hasta que se registre correctamente

    bool registrada = false;

    while (1)
    {
        int cod_op = recibir_cod_op(socket_io);
        if (cod_op == -1){
            log_info(logger, "IO: %d Desconectada abruptamente", io->tipo);
            return NULL;
        }
        else if (cod_op == 0)
        {
            log_info(logger, "IO: %d Desconectada normalmente", io->tipo);
            return NULL;
        }
        switch (cod_op)
        {
        case OP_IO_KS_REGISTER:
        {
            t_list *valores = recibir_paquete(socket_io);

            char *tipo = strdup((char *)list_get(valores, 0));

            io->tipo = tipo_io_desde_string(tipo);

            pthread_mutex_lock(&mutex_lista_io);
            list_add(ios_conectadas, io);
            pthread_mutex_unlock(&mutex_lista_io);
            registrada = true;

            log_info(logger, "## IO %s conectada correctamente", tipo);
            if(io->tipo==IO_STDIN){
                sem_post(&sem_io_libres_stdin);
            }
            if (io->tipo == IO_STDOUT)
            {
                sem_post(&sem_io_libres_stdout);
            }
            if (io->tipo== IO_SLEEP)
            {
                sem_post(&sem_io_libres_sleep);
            }
            
            free(tipo);
            list_destroy_and_destroy_elements(valores, free);

            //verificar si hay pedidos pendientes, si no no hacer nada. con switch? mas facil.
            break;
        }

        case OP_IO_KS_SLEEP_DONE: {
            t_list* paquete_data = recibir_paquete(socket_io);
            int pid = *(int*)list_get(paquete_data, 0);
            t_pcb* pcb = get_pcb_por_id(pid);

            t_syscall_destroy(pcb->syscall);
            pcb->syscall = NULL;

            char* destino_sleep = (leer_estado_pcb(pcb) == SUSP_BLOCK) ? "SUSP. READY" : "READY";
            log_info(logger, "## PID:%d - Finalizó IO_SLEEP y pasa a %s", pcb->pid, destino_sleep);

            desbloquear_proceso(pcb);

            set_io_libre(io);

            list_destroy_and_destroy_elements(paquete_data, free);
            break;
        }
        case OP_IO_KS_STDIN_RESP: {
            t_list* paquete_data = recibir_paquete(socket_io);
            int pid = *(int*)list_get(paquete_data, 0);        
            void* texto = list_get(paquete_data, 1);            
            t_pcb* pcb = get_pcb_por_id(pid);         
            t_syscall* syscall = pcb->syscall;

            t_paquete* paquete = crear_paquete(OP_KS_KM_MEMORY_WRITE_REQUEST, crear_buffer());
            agregar_a_paquete(paquete, &syscall->pid, sizeof(int));
            agregar_a_paquete(paquete, &syscall->args_io_stdin.dir_fisica, sizeof(int));
            agregar_a_paquete(paquete, &syscall->args_io_stdin.size_a_leer, sizeof(int));
            agregar_a_paquete(paquete, texto, syscall->args_io_stdin.size_a_leer);
            enviar_paquete(paquete, conexion_memoria);
            destruir_paquete(paquete);

            list_destroy_and_destroy_elements(paquete_data, free);
            set_io_libre(io);
            break;
        }        
        case OP_IO_KS_STDOUT_DONE:{
            t_list* paquete_data=recibir_paquete(socket_io);
            int pid=*(int*)list_get(paquete_data,0);
            t_pcb* pcb=get_pcb_por_id(pid);
            //log_obligatorio_6
            char* destino_sleep = (leer_estado_pcb(pcb) == SUSP_BLOCK) ? "SUSP. READY" : "READY";
            log_info(logger, "## PID:%d - Finalizó IO_STDOUT y pasa a %s",pid, destino_sleep);
            t_syscall_destroy(pcb->syscall);
            pcb->syscall=NULL;
            desbloquear_proceso(pcb);
            set_io_libre(io);
            list_destroy_and_destroy_elements(paquete_data, free);
            break;
            
        }

        default:
            log_error(logger, "Opcode no reconocido desde IO: %d", cod_op);
            break;
        }
    }

    if (!registrada)
    {
        free(io);
    }

    close(socket_io);
    return NULL;
}

void* atender_kernel_memory (void* arg){

    while (1){
        
        int cod_op = recibir_cod_op(conexion_memoria);

        if (cod_op == -1)
        {
            log_info(logger, "KM Desconectada abruptamente");
            return NULL;
        }
        else if (cod_op == 0)
        {
            log_info(logger, "KM Desconectada normalmente");
            return NULL;
        }

        switch (cod_op) 
        {
            case OP_KM_KS_MEMORY_CORRUPTION: {
                blue_screen();
            }
            case OP_KM_KS_NEW_PROCESS_DONE: {
                t_list* paquete_data = recibir_paquete(conexion_memoria);

                int pid = *(int*)list_get(paquete_data, 0);

                log_info(logger, "Kernel Memory confirmo la creacion del PID: %d", pid);

                sem_post(&sem_procesos_new);

                list_destroy_and_destroy_elements(paquete_data, free);
                
                break;
            }
            case OP_KM_KS_MEMORY_READ_RESP:{ //respuesta de pedido de lectura provocado por syscall stdout.
                t_list* paquete_data= recibir_paquete(conexion_memoria);

                // La respuesta incluye PID, tamaño y contenido para asociar la lectura con la syscall correcta.
                int pid = *(int*)list_get(paquete_data, 0);
                int size = *(int*)list_get(paquete_data, 1);
                void* valor_leido = list_get(paquete_data, 2);

                t_pcb* pcb=get_pcb_por_id(pid);
                // Los argumentos particulares de STDOUT están dentro de syscall_args.
                t_syscall* syscall = pcb->syscall;
                
                syscall->args_io_stdout.datos_a_mostrar = malloc(size);
                memcpy(syscall->args_io_stdout.datos_a_mostrar, valor_leido, size);
                push_pedido_cola_io(syscall, IO_STDOUT);

                list_destroy_and_destroy_elements(paquete_data,free);
                break;
            }
            case OP_KM_KS_MEMORY_WRITE_DONE:{//respúesta de memoria ante pedido de escritura provocado por syscalls io_stdin
                t_list* paquete_data= recibir_paquete(conexion_memoria);
                int pid= *(int*)list_get(paquete_data,0);
                t_pcb* pcb= get_pcb_por_id(pid);
                
                t_syscall_destroy(pcb->syscall);

                pcb->syscall=NULL;

                char* destino_stdin = (leer_estado_pcb(pcb) == SUSP_BLOCK) ? "SUSP. READY" : "READY";
                log_info(logger, "## (%d) finalizó IO y pasa a %s", pcb->pid, destino_stdin);

                desbloquear_proceso(pcb);

                list_destroy_and_destroy_elements(paquete_data,free);
                break;
            }
            case OP_KM_KS_CREATE_SEGMENT_DONE:{
                t_list* paquete_data= recibir_paquete(conexion_memoria);

                if (paquete_data == NULL || list_size(paquete_data) < 1) {
                    log_error(logger, "Respuesta de MEM_ALLOC recibida sin PID");

                    if (paquete_data != NULL) {
                        list_destroy_and_destroy_elements(paquete_data, free);
                    }

                    break;
                }

                int pid= *(int*)list_get(paquete_data,0);
                t_pcb* pcb= get_pcb_por_id(pid);

                if (pcb == NULL) {
                    log_error(logger, "Kernel Memory respondió MEM_ALLOC para PID inexistente: %d", pid);

                    list_destroy_and_destroy_elements(paquete_data, free);
                    break;
                }

                pcb->syscall=NULL;

                /*
                Si estaba en BLOCK, era una solicitud pendiente
                que ahora pudo resolverse.
                */
                if (leer_estado_pcb(pcb) == BLOCK) {
                    log_info(logger,"## (%d) MEM_ALLOC pendiente resuelto",pid);
                                                                                        
                    desbloquear_proceso(pcb);
                } else {
                    /*
                    Caso normal: el segmento se creó inmediatamente
                    y continúa en la misma CPU.
                    */
                    continuar_despues_de_memoria(pcb);
                }

                list_destroy_and_destroy_elements(paquete_data, free);
                break;
            }
            case OP_KM_KS_CREATE_SEGMENT_FAIL:{
                t_list* paquete_data= recibir_paquete(conexion_memoria);

                if (paquete_data == NULL || list_size(paquete_data) < 1) {
                    log_error(logger,"Kernel Memory informó MEM_ALLOC pendiente sin PID");

                    if (paquete_data != NULL) {
                        list_destroy_and_destroy_elements(paquete_data,free);
                    }

                    break;
                }
                int pid= *(int*)list_get(paquete_data,0);
                t_pcb* pcb = get_pcb_por_id(pid);

                if (pcb == NULL) {
                    log_error(logger,"Kernel Memory informó MEM_ALLOC pendiente para PID inexistente: %d",pid);

                    list_destroy_and_destroy_elements(paquete_data,free);

                    break;
                }

                 t_cpu* cpu = pcb->cpu_preferida;

                if (cpu == NULL) {
                    log_error(logger,"PID %d quedó esperando memoria pero no tiene CPU asociada",pid);

                    list_destroy_and_destroy_elements(paquete_data,free);

                    break;
                }

                /*
                La CPU ya no está esperando una respuesta inmediata
                de Kernel Memory.
                */

                pthread_mutex_lock(&mutex_lista_cpu);
                cpu->esperando_respuesta_memoria = false;
                pthread_mutex_unlock(&mutex_lista_cpu);

                pcb->cpu_preferida = NULL;

                /*
                El MEM_ALLOC queda pendiente:
                EXEC → BLOCK.
                */

                bloquear_proceso(pcb);

                /*
                Dejamos la CPU disponible para que otro proceso
                pueda ejecutarse, liberar memoria o suspenderse.
                */
                liberar_cpu(cpu);

                log_info(logger,"## (%d) MEM_ALLOC pendiente por falta de memoria",pid);
                   
                list_destroy_and_destroy_elements(paquete_data,free);
                                                 
                break;
            }
            case OP_KM_KS_SEG_FAULT: {
                t_list* paquete_data = recibir_paquete(conexion_memoria);
                int pid = *(int*)list_get(paquete_data, 0);
                t_pcb* pcb = get_pcb_por_id(pid);
                log_error(logger, "PID %d finalizado por SEG_FAULT", pid);
                terminar_proceso(pcb, "Segmentation fault memoria");
                list_destroy_and_destroy_elements(paquete_data, free);
                break;
            }
            case OP_KM_KS_NEW_STICK_MEMORY:{
                log_info(logger,"Kernel_memory informa nuevo stick");
                solicitar_desuspension_a_km();
                break;
            }
            case OP_KM_KS_MEMORY_ERROR: {
                t_list* paquete_data = recibir_paquete(conexion_memoria);
                int pid = *(int*)list_get(paquete_data, 0);
                t_pcb* pcb = get_pcb_por_id(pid);
                log_error(logger, "Error de memoria para PID %d", pid);
                terminar_proceso(pcb,"Error de Memoria");
                list_destroy_and_destroy_elements(paquete_data, free);
                break;
            }
            case OP_KM_KS_FREE_SEGMENT_DONE:{
                t_list* paquete_data= recibir_paquete(conexion_memoria);

                if (paquete_data == NULL || list_size(paquete_data) < 1) {
                    log_error(logger, "Respuesta de MEM_FREE recibida sin PID");

                    if (paquete_data != NULL) {
                        list_destroy_and_destroy_elements(paquete_data, free);
                    }

                    break;
                }

                int pid= *(int*)list_get(paquete_data,0);
                t_pcb* pcb= get_pcb_por_id(pid);

                if (pcb == NULL) {
                    log_error(logger,"Kernel Memory respondió MEM_FREE para PID inexistente: %d",pid);

                    list_destroy_and_destroy_elements(paquete_data, free);
                    break;
                }

                pcb->syscall = NULL;

                continuar_despues_de_memoria(pcb);

                list_destroy_and_destroy_elements(paquete_data,free);

                solicitar_desuspension_a_km();
                break;
            }
            case OP_KM_KS_FREE_SEGMENT_FAIL: {
                t_list* paquete_data = recibir_paquete(conexion_memoria);
                int pid = *(int*)list_get(paquete_data, 0);
                t_pcb* pcb = get_pcb_por_id(pid);
                log_error(logger, "Kernel Memory no pudo eliminar un segmento del PID %d", pid);
                terminar_proceso(pcb,"Liberacion de Segmento Fallida");
                list_destroy_and_destroy_elements(paquete_data, free);
                break;
            }
            // SUSPENCIÓN
            case OP_KM_KS_SUSPEND_PROCESS_DONE: {
                t_list* paquete_data = recibir_paquete(conexion_memoria);
                int pid = *(int*)list_get(paquete_data, 0);
                t_pcb* pcb = get_pcb_por_id(pid);

                if (pcb != NULL) {
                    add_proceso_a_suspendidos(pcb);
                    log_info(logger, "PID: %d - Kernel Memory confirmó la suspensión", pid);

                    if (leer_estado_pcb(pcb) == SUSP_READY) {
                        solicitar_desuspension_a_km();
                    }
                }

                list_destroy_and_destroy_elements(paquete_data, free);
                break;
            }
            case OP_KM_KS_UNSUSPEND_PROCESS_DONE:{
                t_list* paquete_data = recibir_paquete(conexion_memoria);
                int pid = *(int*)list_get(paquete_data, 0);
                t_pcb* pcb = get_pcb_por_id(pid);

                if (pcb != NULL) {
                    pcb->desuspension_en_curso = false;
                    desuspender_proceso(pcb);
                }

                list_destroy_and_destroy_elements(paquete_data, free);
                break;
                
            }

            case OP_KM_KS_UNSUSPEND_PROCESS_FAIL: {
                t_list* paquete_data = recibir_paquete(conexion_memoria);
                int pid = *(int*)list_get(paquete_data, 0);
                t_pcb* pcb = get_pcb_por_id(pid);

                if (pcb != NULL) {
                    pcb->desuspension_en_curso = false;
                }

                log_info(logger, "No se pudo des-suspender el proceso PID %d. Permanece suspendido", pid);

                list_destroy_and_destroy_elements(paquete_data, free);
                break;
                // Si falla la des-suspensión, el proceso permanece suspendido hasta que haya memoria disponible.
            }   //Cuando falla, permanece en lista_procesos_susp y en SUSP_READY
            case OP_KM_KS_COMPACTATION_REQUEST:{
                manejar_compactacion();
                break;
            }
            case OP_KM_KS_COMPACTATION_DONE: {
                t_list* cpus_bloqueadas = list_create();

                pthread_mutex_lock(&mutex_lista_cpu);

                for (int i = 0; i < list_size(cpus_conectadas); i++) {
                    t_cpu* cpu = list_get(cpus_conectadas, i);

                    if (cpu->bloqueada_por_compactacion) {
                        list_add(cpus_bloqueadas, cpu);
                    }
                }

                pthread_mutex_unlock(&mutex_lista_cpu);

                for (int i = 0; i < list_size(cpus_bloqueadas); i++) {
                    t_cpu* cpu = list_get(cpus_bloqueadas, i);
                    liberar_cpu(cpu);
                }

                list_destroy(cpus_bloqueadas);

                log_info(logger, "## FIN de compactación");
                pthread_mutex_unlock(&mutex_st_scheduler);
                solicitar_desuspension_a_km();

                break;
            }
            case OP_KM_KS_FINISH_PROCESS_RESP: { //Kernel Memory envia una respuesta al finalizar el proceso, KS debe consumirla
                t_list* paquete_data = recibir_paquete(conexion_memoria);
                int resultado = *(int*)list_get(paquete_data, 0);

                
                if (resultado == 1) {
                    log_info(logger, "Kernel Memory confirmó la finalización del proceso");
                } else {
                    log_error(logger, "Kernel Memory informó un error al finalizar un proceso");
                }

                list_destroy_and_destroy_elements(paquete_data, free);
                solicitar_desuspension_a_km();
                break;
            }

        }
    }
    return NULL;
}

//para atender_io
tipo_io_KS tipo_io_desde_string(char *tipo)
{
    if (strcmp(tipo, "STDIN") == 0)
    {
        return IO_STDIN;
    }

    if (strcmp(tipo, "STDOUT") == 0)
    {
        return IO_STDOUT;
    }

    if (strcmp(tipo, "SLEEP") == 0)
    {
        return IO_SLEEP;
    }

    log_error(logger, "Tipo de IO desconocido: %s", tipo);
    return -1;
}

static bool confirmacion_corresponde_a_cpu(t_cpu* cpu, int pid_desalojado) {
    if (cpu == NULL) return false;

    pthread_mutex_lock(&mutex_lista_cpu);
    bool corresponde = cpu->pcb_ejecutando != NULL && cpu->pcb_ejecutando->pid == pid_desalojado;
    pthread_mutex_unlock(&mutex_lista_cpu);

    return corresponde;
}

static void resolver_desalojo_normal(t_cpu* cpu, t_pcb* pcb_best) {
    desalojar_proceso(pcb_best, cpu);
    sem_post(&sem_desalojo);
}

static void resolver_desalojo_despues_de_exit(t_cpu* cpu, int pid_desalojado, t_pcb* pcb_best) {
    pthread_mutex_lock(&mutex_lista_cpu);

    bool habia_desalojo_pendiente = cpu->pedido_desalojo;

    cpu->pedido_desalojo = false;
    cpu->libre = true;
    cpu->pcb_ejecutando = NULL;
    cpu->bloqueada_por_compactacion = false;

    pthread_mutex_unlock(&mutex_lista_cpu);

    if (habia_desalojo_pendiente && pcb_best != NULL) {
        cambiar_estado_pcb(pcb_best, EXEC);

        pthread_mutex_lock(&mutex_lista_cpu);

        cpu->libre = false;
        cpu->pcb_ejecutando = pcb_best;
        cpu->dispatch_id++;

        pthread_mutex_unlock(&mutex_lista_cpu);

        enviar_dispatch_a_cpu(cpu, pcb_best);

        log_info(logger, "ST_SCHEDULER: PID %d finalizó durante el desalojo; se despacha PID %d en CPU %d", pid_desalojado, pcb_best->pid, cpu->id_cpu);
    } else {
        if (pcb_best == NULL) log_warning(logger, "El PID %d elegido para el desalojo ya no existe", pid_desalojado);
        sem_post(&sem_cpus_libres);
        sem_post(&sem_pedidos_replanificar_st);
    }

    sem_post(&sem_desalojo);
}

static void manejar_confirmacion_desalojo(t_cpu* cpu, int pid_desalojado, int pid_best) {
    t_pcb* pcb_best = get_pcb_por_id(pid_best);

    if (confirmacion_corresponde_a_cpu(cpu, pid_desalojado)) {
        if (pcb_best == NULL) {
            log_error(logger, "No se encontró al PID %d después de confirmar el desalojo", pid_best);

            pthread_mutex_lock(&mutex_lista_cpu);

            t_pcb* pcb_interrumpido = cpu->pcb_ejecutando;

            cpu->pedido_desalojo = false;
            cpu->pcb_ejecutando = NULL;
            cpu->libre = true;
            cpu->bloqueada_por_compactacion = false;
            cpu->dispatch_id++;

            pthread_mutex_unlock(&mutex_lista_cpu);

            if (pcb_interrumpido != NULL && pcb_interrumpido->estado == EXEC) {
                cambiar_estado_pcb(pcb_interrumpido, READY);
                push_cola_ready(pcb_interrumpido);
            }

            sem_post(&sem_desalojo);
            sem_post(&sem_cpus_libres);
            sem_post(&sem_pedidos_replanificar_st);
            return;
        }

        resolver_desalojo_normal(cpu, pcb_best);
        return;
    }

    resolver_desalojo_despues_de_exit(cpu, pid_desalojado, pcb_best);
}

static void continuar_despues_de_memoria(t_pcb* pcb) {
    if (pcb == NULL) {
        return;
    }

    t_cpu* cpu = pcb->cpu_preferida;
    bool sigue_en_cpu = false;

    pthread_mutex_lock(&mutex_lista_cpu);

    if (cpu != NULL) {
        /*
         Limpiamos la espera aunque el proceso haya sido desalojado
         durante una compactación.
         */
        cpu->esperando_respuesta_memoria = false;

        sigue_en_cpu =
            cpu->pcb_ejecutando == pcb &&
            !cpu->libre &&
            !cpu->bloqueada_por_compactacion;
    }

    pthread_mutex_unlock(&mutex_lista_cpu);
    pcb->cpu_preferida = NULL;

    if (sigue_en_cpu) {
        /*
         Caso normal: no hubo compactación.
         El mismo PID continúa en la misma CPU.
         */
        resolver_syscall_no_bloqueante(cpu);
        return;

    } 
    if (leer_estado_pcb(pcb) == READY) {
        sem_post(&sem_pedidos_replanificar_st);
        return;
    }

    log_warning(logger,"PID %d finalizó una syscall de memoria en estado inesperado",pcb->pid);
}