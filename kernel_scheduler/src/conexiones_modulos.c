#include "conexiones_modulos.h"
#include "planificacion.h"
#include "syscalls.h"
#include "mutex_KS.h"

// Atender CPU
void *atender_cpu(void *arg)
{
    int socket_cpu = *(int *)arg;
    free(arg);

    t_cpu *cpu = malloc(sizeof(t_cpu));

    cpu->id_cpu = contador_cpu++;
    cpu->socket_dispatch = socket_cpu;
    cpu->socket_interrupt = socket_cpu;
    cpu->libre = true;
    cpu->pcb_ejecutando = NULL;

    pthread_mutex_lock(&mutex_CPUs);
    list_add(cpus_conectadas, cpu);
    pthread_mutex_unlock(&mutex_CPUs);

    log_info(logger, "## CPU %d Conectada", cpu->id_cpu);

    sem_post(&sem_cpus_libres);

    while (1)
    {
        int cod_op = recibir_cod_op(socket_cpu);

        if (cod_op == -1)
        {
            log_info(logger, "CPU %d Desconectada", cpu->id_cpu);
            break;
        }
        // Poner respuestas de CPU
        // Syscall, fin de proceso, bloquero por IO, etc
        switch (cod_op) //importante. Cada syscall implica pasar el proceso a estado BLOCK.
        {
            case OP_CPU_KS_QUANTUM:{ //revisar.Valido solo si cpu nos avisa que fue interrumpido por quantum. Si no es el caso entonces agregar liberacion de cpu.
                manejar_quantum_completo(cpu);
                break;
            }
            case OP_CPU_KS_SLEEP_REQUEST:{
                manejar_sleep(cpu);
                break;
            }
            case OP_CPU_KS_STDIN_REQUEST:{
                manejar_stdin(cpu);
                break;
            }
            case OP_CPU_KS_STDOUT_REQUEST:{
                manejar_stdout(cpu);
                break;
            }
            case OP_CPU_KS_INIT_PROC_REQUEST:{
                manejar_init_proc(cpu);
                break;
            }
            case OP_CPU_KS_EXIT_REQUEST:{
                manejar_exit(cpu);
                break;
            }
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
        
            case OP_CPU_KS_MEM_FREE_REQUEST:{
                //enviar pedido a memoria

                break;
            }
            case OP_CPU_KS_INTERRUPT:{
                t_list* paquete_data=recibir_paquete(socket_cpu);
                int pid=*(int*)list_get(paquete_data,0);
                int motivo=*(int*)list_get(paquete_data,1);
                t_pcb* pcb= get_pcb_por_id(pid);

                switch (motivo)
                {
                case FIN_QUANTUM:{
                    t_st_scheduler_request* request= t_st_scheduler_request_create(INTERRUPTION_QUANTUM_DONE,pcb);
                    push_cola_st_scheduler(request);
                    break;
                }
                case DESALOJO_PRIORIDAD:{
                    int pid_best=*(int*)list_get(paquete_data,2);
                    t_list* args= list_create();
                    list_add(args,cpu);
                    list_add(pid_best);
                    //la lista no se libera, la libera el st_cheduler.
                    t_st_scheduler_request* request= t_st_scheduler_request_create(INTERRUPTION_PREEMTION_DONE,args);
                    push_cola_st_scheduler(request);
                    break;
                }
                case COMPACTACION:{
                    t_st_scheduler_request* request= t_st_scheduler_request_create(INTERRUPTION_COMPACTATION_DONE,pcb);
                    push_cola_st_scheduler(request);
                    break;
                }
                list_destroy_and_destroy_elements(valores, free);
            }
            default:{
                log_error(logger, "Opcode no reconocido desde CPU: %d", cod_op);
                break;
            }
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

    bool registrada = false;

    while (1)
    {
        int cod_op = recibir_cod_op(socket_io);

        if (cod_op == -1)
        {
            log_info(logger, "IO desconectada");
            break;
        }

        switch (cod_op)
        {
        case OP_IO_KS_REGISTER:
        {
            t_list *valores = recibir_paquete(socket_io);

            char *tipo = strdup((char *)list_get(valores, 0));

            io->tipo = tipo_io_desde_string(tipo);

            pthread_mutex_lock(&mutex_IOs);
            list_add(ios_conectadas, io);
            pthread_mutex_unlock(&mutex_IOs);

            registrada = true;

            log_info(logger, "## IO %s conectada correctamente", tipo);

            free(tipo);
            list_destroy_and_destroy_elements(valores, free);

            //verificar si hay pedidos pendientes, si no no hacer nada. con switch? mas facil.
            break;
        }

        case OP_IO_KS_SLEEP_DONE:{
            t_list* paquete_data=recibir_paquete(socket_io);
            int pid=*(int*)list_get(paquete_data,0);
            t_pcb* pcb= get_pcb_por_id(pid);

            t_syscall_destroy(pcb->syscall);
            pcb->syscall=NULL;

            t_st_scheduler_request* request= t_st_scheduler_request_create(UNBLOCK_PROCESS,pcb);
            push_cola_st_scheduler(request);
            set_io_libre(io);

            list_destroy_and_destroy_elements(paquete_data, free);
            break;
        }
        case OP_IO_KS_STDIN_RESP:
        {
            /*
                IO STDIN devuelve los bytes leídos.
                Para checkpoint 2 podemos recibirlos y desbloquear.
                Para checkpoint 3: mandar esos bytes a Memory con OP_KS_KM_WRITE.
            */

            t_list* paquete_data=recibir_paquete(socket_io);
            int pid=*(int*)list_get(paquete_data,0);
            char* texto=(char*)list_get(paquete_data,1);

            t_syscall* syscall = (t_syscall*)io->pcb_bloqueado->syscall;
            t_syscall_stdin_args* args = (t_syscall_stdin_args*) syscall->syscall_args;//necesario para obtener la dir_fisica.

            t_paquete* paquete = crear_paquete(OP_KS_KM_WRITE, crear_buffer());
            agregar_a_paquete(paquete, &(args->pid), sizeof(int));
            agregar_a_paquete(paquete, texto, string_length(texto) + 1);//+1 para agregar el /0
            agregar_a_paquete(paquete, &(args->dir_fisica), sizeof(int));
            enviar_paquete(paquete, conexion_memoria);
            list_destroy_and_destroy_elements(paquete_data, free);
            //no pedimos desbloqueo por que aun falta cosas en KM
            set_io_libre(io);
    
            break;
        }

        case OP_IO_KS_STDOUT_DONE:{
            t_list* paquete_data=recibir_paquete(socket_io);
            int pid=*(int*)list_get(paquete_data,0);
            t_pcb* pcb= io->pcb_bloqueado;

            t_syscall_destroy(pcb->syscall);
            pcb->syscall=NULL;


            t_st_scheduler_request* request= t_st_scheduler_request_create(UNBLOCK_PROCESS,pcb);
            push_cola_st_scheduler(request);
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
            log_info(logger, "Kernel_memory Desconectada");
            break;
        }

        switch (cod_op) 
        {
            case OP_KM_KS_READ_RESP:{ //respuesta de pedido de lectura provocado por syscall stdout.
                t_list* paquete_data= recibir_paquete(conexion_memoria);
                int pid= *(int*)list_get(paquete_data,0);
                char* valor_leido=(char*)list_get(paquete_data,0); 
                t_pcb* pcb=get_pcb_por_id(pid);
            
                t_syscall_stdout_args* args= (t_syscall_stdout_args*) (pcb->syscall->syscall_args);
                args->texto_a_mostrar= strdup(valor_leido);
                push_pedido_cola_io(pcb->syscall,IO_STDOUT);
                list_destroy_and_destroy_elements(paquete_data,free);
                break;
            }
            case OP_KM_KS_WRITE_DONE:{//respúesta de memoria ante pedido de escritura provocado por syscalls io_stdin
                t_list* paquete_data= recibir_paquete(conexion_memoria);
                int pid= *(int*)list_get(paquete_data,0);
                t_pcb* pcb= get_pcb_por_id(pid);

                t_st_scheduler_request* request= t_st_scheduler_request_create(UNBLOCK_PROCESS,pcb);
                push_cola_st_scheduler(request);

                t_syscall_destroy(pcb->syscall);
                pcb->syscall=NULL;

                list_destroy_and_destroy_elements(paquete_data,free);
            }
            case OP_KM_KS_COMPACT_MEMORY_DONE:{
                t_pcb* pcb =queue_peek(lista_procesos_susp);
                t_paquete* paquete= crear_paquete(OP_KS_KM_UNSUSPENDED_PROCESS_REQUEST,crear_buffer());
                agregar_a_paquete(paquete,&pcb->pid,sizeof(int));
                enviar_paquete(paquete,conexion_memoria) ;
                list_destroy_and_destroy_elements(paquete,free);
                break;
            }
            case OP_KM_KS_SEGMENT_CREATE_DONE:{
                t_list* paquete_data= recibir_paquete(conexion_memoria);
                int pid= *(int*)list_get(paquete_data,0);
                t_pcb* pcb= get_pcb_por_id(pid);
                t_st_scheduler_request* request= t_st_scheduler_request_create(UNBLOCK_PROCESS,pcb);
                push_cola_st_scheduler(request);

                t_syscall_destroy(pcb->syscall);//tal vez pasar directamente el pcb?
                pcb->syscall=NULL;

                break;
            }
            case OP_KM_KS_SEGMENT_CREATE_FAIL:{
                t_list* paquete_data= recibir_paquete(conexion_memoria);
                int pid= *(int*)list_get(paquete_data,0);
                t_pcb* pcb= get_pcb_por_id(pid);
                //logica //revisar. Que se debe hacer? se manda a exit?, se bloquea ? si se bloquea como lo despertamos despues.
                break;
            }
            case OP_KM_KS_NEW_STICK_MEMORY:{
                t_pcb* pcb =queue_peek(lista_procesos_susp);
                t_paquete* paquete= crear_paquete(OP_KS_KM_UNSUSPENDED_PROCESS_REQUEST,crear_buffer());
                agregar_a_paquete(paquete,&pcb->pid,sizeof(int));
                enviar_paquete(paquete,conexion_memoria) ;
                list_destroy_and_destroy_elements(paquete,free);
                break;

                break;
            }
             case OP_KM_KS_MEM_FREE_DONE:{
                t_list* paquete_data= recibir_paquete(conexion_memoria);
                int pid= *(int*)list_get(paquete_data,0);
                t_pcb* pcb= get_pcb_por_id(pid);
                t_st_scheduler_request* request= t_st_scheduler_request_create(UNBLOCK_PROCESS,pcb);
                push_cola_st_scheduler(request);
                list_destroy_and_destroy_elements(paquete,free);

                t_pcb* pcb_2 =queue_peek(lista_procesos_susp);
                t_paquete* paquete= crear_paquete(OP_KS_KM_UNSUSPENDED_PROCESS_REQUEST,crear_buffer());
                agregar_a_paquete(paquete,&pcb_2->pid,sizeof(int));
                enviar_paquete(paquete,conexion_memoria) ;
                list_destroy_and_destroy_elements(paquete,free);
              
                break;
            }
            case OP_KM_KS_UNSUSPEND_PROCESS_DONE:{
                t_list* paquete_data= recibir_paquete(conexion_memoria);
                int pid= *(int*)list_get(paquete_data,0);
                desuspender_proceso(get_pcb_por_id(pid));
                push_cola_ready(get_pcb_por_id(pid))
                list_destroy_and_destroy_elements(paquete_data,free);
                
            }

            case OP_KM_KS_UNSUSPEND_PROCESS_FAIL:{
                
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