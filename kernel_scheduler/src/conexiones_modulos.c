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

        case OP_KS_IO_SLEEP_DONE:
            t_list* paquete_data=recibir_paquete(socket_io);
            int pid=*(int*)list_get(paquete_data,0);
            t_pcb* pcb= get_pcb_por_id(pid);
            finalizar_io(io); 

            t_pedido_io* pedido_io= pop_pedido_cola_io(IO_SLEEP);//dentro de usan mutex
            if (pedido_io==NULL) //NULL -> no existen pedidos.
            {
                break;
            }
            //atendemos el pedido.
            
            t_io_kernel* io_libre= get_io_libre(IO_SLEEP);
            set_io_ocupada(io_libre,pcb);
    
            t_paquete* paquete= crear_paquete(OP_KS_IO_SLEEP);
            agregar_a_paquete(paquete,pedido_io->sleep_ms,sizeof(int));
            enviar_paquete(paquete,io_libre->socket);

            break;

        case OP_KS_IO_STDIN_RESP:
        {
            /*
                IO STDIN devuelve los bytes leídos.
                Para checkpoint 2 podemos recibirlos y desbloquear.
                Para checkpoint 3: mandar esos bytes a Memory con OP_KS_KM_WRITE.
            */

            t_list *valores = recibir_paquete(socket_io);

            // void* datos = list_get(valores, 0);

            list_destroy_and_destroy_elements(valores, free);

            finalizar_io(io);

            //verificar si hay pedidos pendientes, si no no hacer nada.
            break;
        }

        case OP_IO_STDOUT_DONE:
            finalizar_io(io);
            t_pedido_io* pedido_io= pop_pedido_cola_io(IO_STDOUT);//dentro de usan mutex
            if (pedido_io==NULL) //NULL -> no existen pedidos.
            {
                break;
            }
            //atendemos el pedido.
            
            t_io_kernel* io_libre= get_io_libre(IO_STDOUT);
            set_io_ocupada(io_libre,pcb);
    
            t_paquete* paquete= crear_paquete(OP_KS_KM_READ); //los unicos que disparan esta operacion es la syscall STDOUT, entonces en READ_RESP debe 
            agregar_a_paquete(paquete,pedido_io->dir_fisica,sizeof(int));
            agregar_a_paquete(paquete,pedido_io->total_a_leer,sizeof(int));
            enviar_paquete(paquete,io_libre->socket);

            break;
    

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
        case 1: //respuesta de syscall stidin
            t_list* paquete_data= recibir_paquete(socket_io);
            list_get(paquete_data,0);

            
            break;
        case 2://respúesta de stdout
           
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