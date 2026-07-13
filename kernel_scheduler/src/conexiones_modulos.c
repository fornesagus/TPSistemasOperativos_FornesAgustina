#include "conexiones_modulos.h"
#include "kernel_scheduler.h"
#include "planificacion.h"
#include "syscalls.h"
#include "mutex_KS.h"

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
            log_info(logger, "CPU ID:<%d> Desconectada abruptamente", cpu->id_cpu);
            return NULL;
        }
        else if (cod_op == 0)
        {
            log_info(logger, "CPU ID:<%d> Desconectada normalmente", cpu->id_cpu);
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
                //contador_cpu++;
                
                pthread_mutex_lock(&mutex_lista_cpu);
                list_add(cpus_conectadas, cpu);
                pthread_mutex_unlock(&mutex_lista_cpu);
                //log_obligatorio_2
                log_info(logger, "## CPU ID:<%d> Conectada", cpu->id_cpu);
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
    
            case OP_CPU_KS_INTERRUPT_QUANTUM:{
                log_info(logger, "CPU %d interrumpido por quantum,proceso PID <%d> ", cpu->id_cpu, cpu->pcb_ejecutando->pid);
                interrumpir_cpu(cpu);
                
                break;
            }
            case OP_CPU_KS_INTERRUPT_PREEMTION:{
                t_list* paquete_data=recibir_paquete(socket_cpu);
                int pid=*(int*)list_get(paquete_data,0);
                int pid_best=*(int*)list_get(paquete_data,1);
                t_pcb* pcb=get_pcb_por_id(pid_best);
                desalojar_proceso(pcb,cpu);

                break;
            }     
            case OP_CPU_KS_INTERRUPT_COMPACTATION:{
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
            }
            case OP_CPU_KS_INTERRUPT_SYSCALL: {
                t_list* datos = recibir_paquete(socket_cpu);
                // La CPU confirmó que terminó la syscall y guardó el contexto
                // No hace falta hacer nada más, el KS ya procesó la syscall antes
                list_destroy_and_destroy_elements(datos, free);
                interrumpir_cpu(cpu); // si no hay pcb ejecutando enotnces libera_cpu.
                //posible problema con syscall exit.No deberia interrumpir CPU si no que deberia liberarlo. Arreglado al modificar interrumpir_cpu.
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

        case OP_IO_KS_SLEEP_DONE:{
            t_list* paquete_data=recibir_paquete(socket_io);
            int pid=*(int*)list_get(paquete_data,0);
            t_pcb* pcb= get_pcb_por_id(pid);
            //log_obligatorio_6
            log_info(logger, "## PID: <%d> - Finalizo IO_SLEEP y Pasa a READY/ READY_SUSPENDED", pcb->pid);
            t_syscall_destroy(pcb->syscall);
            pcb->syscall=NULL;

            desbloquear_proceso(pcb);
            set_io_libre(io);
            
            list_destroy_and_destroy_elements(paquete_data, free);
            break;
        }
        case OP_IO_KS_STDIN_RESP: {
            t_list* paquete_data = recibir_paquete(socket_io);
            t_pcb* pcb = io->pcb_bloqueado;
            void* texto = list_get(paquete_data, 0);
            t_syscall* syscall = pcb->syscall;
            t_syscall_stdin_args* args = syscall->syscall_args;

            log_info(logger, "## PID: <%d> - Finalizó IO_STDIN", pcb->pid);

            t_paquete* paquete = crear_paquete(OP_KS_KM_MEMORY_WRITE_REQUEST, crear_buffer());
            agregar_a_paquete(paquete, &args->pid, sizeof(int));
            agregar_a_paquete(paquete, &args->dir_fisica, sizeof(int));
            agregar_a_paquete(paquete, &args->size, sizeof(int));
            agregar_a_paquete(paquete, texto, args->size);
            enviar_paquete(paquete, conexion_memoria); //[pid, dirección, tamaño, contenido]
            destruir_paquete(paquete);

            list_destroy_and_destroy_elements(paquete_data, free);
            set_io_libre(io);
            break;
        }
        case OP_IO_KS_STDOUT_DONE:{
            t_list* paquete_data=recibir_paquete(socket_io);
            //int pid=*(int*)list_get(paquete_data,0);
            t_pcb* pcb= io->pcb_bloqueado;
            //log_obligatorio_6
            log_info(logger, "## PID: <%d> - Finalizo IO_STDOUT y Pasa a READY/ READY_SUSPENDED", pcb->pid);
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
            case OP_KM_KS_MEMORY_READ_RESP:{ //respuesta de pedido de lectura provocado por syscall stdout.
                t_list* paquete_data= recibir_paquete(conexion_memoria);
                int pid= *(int*)list_get(paquete_data,0);
                char* valor_leido=(char*)list_get(paquete_data,0); 
                t_pcb* pcb=get_pcb_por_id(pid);
            
                t_syscall_stdout_args* args= (t_syscall_stdout_args*) (pcb->syscall);
                args->texto_a_mostrar= strdup(valor_leido);
                push_pedido_cola_io(pcb->syscall,IO_STDOUT);
                list_destroy_and_destroy_elements(paquete_data,free);
                break;
            }
            case OP_KM_KS_MEMORY_WRITE_DONE:{//respúesta de memoria ante pedido de escritura provocado por syscalls io_stdin
                t_list* paquete_data= recibir_paquete(conexion_memoria);
                int pid= *(int*)list_get(paquete_data,0);
                t_pcb* pcb= get_pcb_por_id(pid);
                
                t_syscall_destroy(pcb->syscall);

                pcb->syscall=NULL;
                desbloquear_proceso(pcb);
            
                list_destroy_and_destroy_elements(paquete_data,free);
                break;
            }
            
            case OP_KM_KS_CREATE_SEGMENT_DONE:{
                t_list* paquete_data= recibir_paquete(conexion_memoria);
                int pid= *(int*)list_get(paquete_data,0);
                t_pcb* pcb= get_pcb_por_id(pid);
                pcb->syscall=NULL;
                desbloquear_proceso(pcb);
                list_destroy_and_destroy_elements(paquete_data,free);
                break;
            }
            case OP_KM_KS_CREATE_SEGMENT_FAIL:{
                t_list* paquete_data= recibir_paquete(conexion_memoria);
                int pid= *(int*)list_get(paquete_data,0);
                t_pcb* pcb= get_pcb_por_id(pid);
                terminar_proceso(pcb);
                list_destroy_and_destroy_elements(paquete_data,free);
                break;
            }
            case OP_KM_KS_SEG_FAULT: {
                t_list* paquete_data = recibir_paquete(conexion_memoria);
                int pid = *(int*)list_get(paquete_data, 0);
                t_pcb* pcb = get_pcb_por_id(pid);
                log_error(logger, "PID %d finalizado por SEG_FAULT", pid);
                terminar_proceso(pcb);
                list_destroy_and_destroy_elements(paquete_data, free);
                break;
            }
            case OP_KM_KS_NEW_STICK_MEMORY:{
                solicitar_desuspension_a_km();
                break;
            }
            case OP_KM_KS_MEMORY_ERROR: {
                t_list* paquete_data = recibir_paquete(conexion_memoria);
                int pid = *(int*)list_get(paquete_data, 0);
                t_pcb* pcb = get_pcb_por_id(pid);
                log_error(logger, "Error de memoria para PID %d", pid);
                terminar_proceso(pcb);
                list_destroy_and_destroy_elements(paquete_data, free);
                break;
            }
            case OP_KM_KS_FREE_SEGMENT_DONE:{
                t_list* paquete_data= recibir_paquete(conexion_memoria);
                int pid= *(int*)list_get(paquete_data,0);
                t_pcb* pcb= get_pcb_por_id(pid);
                desbloquear_proceso(pcb);
                list_destroy_and_destroy_elements(paquete_data,free);

                solicitar_desuspension_a_km();
              
                break;
            }
            case OP_KM_KS_FREE_SEGMENT_FAIL: {
                t_list* paquete_data = recibir_paquete(conexion_memoria);
                int pid = *(int*)list_get(paquete_data, 0);
                t_pcb* pcb = get_pcb_por_id(pid);
                log_error(logger, "Kernel Memory no pudo eliminar un segmento del PID %d", pid);
                terminar_proceso(pcb);
                list_destroy_and_destroy_elements(paquete_data, free);
                break;
            }
            case OP_KM_KS_UNSUSPEND_PROCESS_DONE:{
                t_list* paquete_data= recibir_paquete(conexion_memoria);
                int pid= *(int*)list_get(paquete_data,0);
                desuspender_proceso(get_pcb_por_id(pid));
                list_destroy_and_destroy_elements(paquete_data,free);
                break;
                
            }

            case OP_KM_KS_UNSUSPEND_PROCESS_FAIL:{
                //revisar,preguntar qu se hace;
                break;
            }
            case OP_KM_KS_COMPACTATION_REQUEST:{
                manejar_compactacion();
            }
            case OP_KM_KS_COMPACTATION_DONE:{
                //liberamos todas las cpus
                pthread_mutex_lock(&mutex_lista_cpu);
                for (int i = 0; i < list_size(cpus_conectadas); i++)
                {
                    t_cpu* cpu =list_get(cpus_conectadas,i);
                    liberar_cpu(cpu);
                } 
                pthread_mutex_unlock(&mutex_lista_cpu);
                //activamos nuevamente el st_scheduler
                pthread_mutex_unlock(&mutex_st_scheduler);
                //intentamos desuspender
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