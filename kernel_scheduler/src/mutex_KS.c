#include "mutex_KS.h"
#include "planificacion.h"
#include "syscalls.h"
// REVISAR ESTAS FUNCIONES DE MUTEX
void manejar_mutex_create(t_cpu *cpu)
{
    t_list *valores = recibir_paquete(cpu->socket_dispatch);
    char *nombre = strdup((char *)list_get(valores, 1));
    t_pcb* pcb= cpu->pcb_ejecutando;

    pthread_mutex_lock(&mutex_mutexes);

    t_mutex_kernel *existente = buscar_mutex(nombre);

    if (existente != NULL)//intenta crear un mutex con nombre ya existente
    {
        pthread_mutex_unlock(&mutex_mutexes);
        log_error(logger, "PID %d intentó crear mutex [%s] con nombre ya existente", pcb->pid, nombre);
        free(nombre);
        list_destroy_and_destroy_elements(valores, free);
        return;
    }

    t_mutex_kernel *nuevo = malloc(sizeof(t_mutex_kernel));
    nuevo->nombre = strdup(nombre);
    nuevo->pid_proceso_actual = -1;
    nuevo->cola_bloqueados = queue_create();
    list_add(lista_mutex, nuevo);

    pthread_mutex_unlock(&mutex_mutexes);

    log_info(logger, "## (%d) - Solicitó syscall: MUTEX_CREATE", cpu->pcb_ejecutando->pid);

    free(nombre);
    list_destroy_and_destroy_elements(valores, free);
}

void manejar_mutex_lock(t_cpu *cpu)
{
    t_pcb *pcb = cpu->pcb_ejecutando;

    t_list *valores = recibir_paquete(cpu->socket_dispatch);
    char *nombre = strdup((char *)list_get(valores, 1));

    //bloquear_proceso(pcb); //puede pasar a BLOCK o READY, eso se decide al manejar la syscall.
    liberar_cpu(cpu);

    log_info(logger, "## (%d) - Solicitó syscall: MUTEX_LOCK", cpu->pcb_ejecutando->pid);
    t_syscall* syscall= syscall_mutex_create(pcb->pid,cpu->id_cpu,SYSCALL_MUTEX_LOCK,nombre);
    push_cola_pedidos_syscalls(syscall);

    list_destroy_and_destroy_elements(valores, free);
}

void manejar_mutex_unlock(t_cpu *cpu)
{
    t_pcb *pcb = cpu->pcb_ejecutando;

    t_list *valores = recibir_paquete(cpu->socket_dispatch);
    char *nombre = strdup((char *)list_get(valores, 1));

    log_info(logger, "## (%d) - Solicitó syscall: MUTEX_UNLOCK", cpu->pcb_ejecutando->pid);
    t_syscall* syscall= syscall_mutex_create(pcb->pid,cpu->id_cpu,SYSCALL_MUTEX_UNLOCK,nombre);
    push_cola_pedidos_syscalls(syscall);
    
    list_destroy_and_destroy_elements(valores, free);
}

t_mutex_kernel *buscar_mutex(char *nombre)
{
    for (int i = 0; i < list_size(lista_mutex); i++)
    {
        t_mutex_kernel *mutex = list_get(lista_mutex, i);

        if (strcmp(mutex->nombre, nombre) == 0)
        {
            return mutex;
        }
    }

    return NULL;
}

void recalcular_prioridad(t_pcb* pcb) {
    // revisa los recursos tomados por el proceso y si existe algun proceso bloqueado de mayor prioridad (menor numero) por alguno de los recursos tomados entonces heredara la mayor prioridad.
    int prioridad = pcb->prioridad_original;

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
}
