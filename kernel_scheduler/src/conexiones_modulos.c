#include "conexiones_modulos.h"
#include "planificacion.h"
#include "syscalls_io.h"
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
        case OP_CPU_KS_QUANTUM: //revisar.Valido solo si cpu nos avisa que fue interrumpido por quantum. Si no es el caso entonces agregar liberacion de cpu.
            manejar_quantum_completo(cpu);
            break;
        case OP_CPU_KS_SLEEP_REQUEST:
            manejar_sleep(cpu);
            break;

        case OP_CPU_KS_STDIN_REQUEST:
            manejar_stdin(cpu);
            break;

        case OP_CPU_KS_STDOUT_REQUEST:
            manejar_stdout(cpu);
            break;

        case OP_CPU_KS_INIT_PROC_REQUEST:
            manejar_init_proc(cpu);
            break;

        case OP_CPU_KS_EXIT_REQUEST:
            manejar_exit(cpu);
            break;

        case OP_CPU_KS_MUTEX_CREATE_REQUEST:
            manejar_mutex_create(cpu);
            break;

        case OP_CPU_KS_MUTEX_LOCK_REQUEST:
            manejar_mutex_lock(cpu);
            break;

        case OP_CPU_KS_MUTEX_UNLOCK_REQUEST:
            manejar_mutex_unlock(cpu);
            break;

        default:
            log_error(logger, "Opcode no reconocido desde CPU: %d", cod_op);
            break;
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

            t_pedido_io_destroy(pcb->syscall);
            pcb->syscall=NULL;
            desbloquear_proceso(pcb);

            //ante de marcar io como libre verificamos cola de ios

            t_pedido_io_sleep* pedido_io=(t_pedido_io_sleep*) pop_pedido_cola_io(IO_SLEEP);//dentro de usan mutex
            if (pedido_io==NULL) //NULL -> no existen pedidos.
            {
                set_io_libre(io);
                list_destroy_and_destroy_elements(paquete_data,free);
                break;
            }
            //no lo agregamos a pcb->syscall, este ya fue agregado antes de entrar a la cola.

            t_paquete* paquete= crear_paquete(OP_KS_IO_SLEEP);
            agregar_a_paquete(paquete,pedido_io->sleep_ms,sizeof(int));
            enviar_paquete(paquete,io_libre->socket);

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

            t_syscall_io_stdin* syscall_io_stdin=(t_syscall_io_stdin*)io->pcb_bloqueado->syscall;

            t_paquete* paquete=crear_paquete(OP_KS_KM_WRITE,crear_buffer());
            agregar_a_paquete(paquete,&pid,sizeof(int));
            agregar_a_paquete(paquete,texto,string_length(texto)+1);//+1 para agregar el /0
            agregar_a_paquete(paquete,syscall_io_stdin->dir_fisica,sizeof(int));
            enviar_paquete(paquete,conexion_memoria);
            list_destroy_and_destroy_elements(valores, free);

            set_io_libre(io);
    
            break;
        }

        case OP_IO_KS_STDOUT_DONE:{
            t_list* paquete_data=recibir_paquete(socket_io);
            int pid=*(int*)list_get(paquete_data,0);
            t_pcb* pcb_io_terminada= io->pcb_bloqueado;

            t_syscall_destroy(pcb_io_terminada->syscall);
            pcb_io_terminada->syscall=NULL;
            desbloquear_proceso(pcb_io_terminada);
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
        
        int cod_op = recibir_cod_op(socket_cpu);

        if (cod_op == -1)
        {
            log_info(logger, "Kernel_memory %d Desconectada");
            break;
        }

        switch (cod_op) 
        {
        case OP_KM_KS_READ_RESP: //respuesta de pedido de lectura provocado por syscall stdout.
            t_list* paquete_data= recibir_paquete(socket_io);
            int pid= *(int*)list_get(paquete_data,0);
            char* valor_leido=(char*)list_get(paquete_data,0); 
            //t_pcb* pcb=get_pcb_por_id(pid);

            //verficamos si el pedido es por una syscall.
            //Redundante de momento ya que READ_MEMORY solo la disparan syscalls. Tal vez posible uso en futuro
            /* if (pcb->syscall==NULL)
            {
                
            } */
            t_io_kernel* io_libre= get_io_libre(IO_STDOUT);

            if (io_libre==NULL)// -> guadarmos pedido en cola.
            {   
                t_pedido_io_stdout* pedido_io= t_pedido_io_stdout_create(pid,string_length(valor_leido));
                push_pedido_cola_io(pedido_io,IO_STDOUT);
                list_destroy_and_destroy_elements(paquete_data);
                break;
            }

            t_paquete* paquete= crear_paquete(OP_KS_IO_STDOUT,crear_buffer());
            agregar_a_paquete(paquete,&pid,sizeof(int));
            agregar_a_paquete(paquete,valor_leido,string_length(valor_leido)+1);//sumamos +1 para el /0
            enviar_paquete(paquete,io_libre->socket);
            list_destroy_and_destroy_elements(paquete_data);

            break;
        case OP_KM_KS_WRITE_DONE://respúesta de memoria ante pedido de escritura provocado por syscalls io_stdin
           
            break;
        }
    }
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