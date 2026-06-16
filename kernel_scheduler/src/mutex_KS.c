#include "mutex_KS.h"
#include "planificacion.h"

//#include "syscalls_io.h"


// REVISAR ESTAS FUNCIONES DE MUTEX
void manejar_mutex_create(t_cpu *cpu)
{
    t_list *valores = recibir_paquete(cpu->socket_dispatch);
    char *nombre = strdup((char *)list_get(valores, 1));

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

    pthread_mutex_lock(&mutex_mutexes);

    t_mutex_kernel *mutex = buscar_mutex(nombre);

    if (mutex == NULL)
    {
       pthread_mutex_unlock(&mutex_mutexes);
        log_error(logger, "PID %d intentó usar mutex %s que no existe", pcb->pid, nombre);
        free(nombre);
        list_destroy_and_destroy_elements(valores, free);
        return;
        
    }

    if (mutex->pid_proceso_actual == -1)
    {
        mutex->pid_proceso_actual = pcb->pid;
        list_add( pcb->mutex_poseidos,mutex);
        pthread_mutex_unlock(&mutex_mutexes);

        cambiar_estado_pcb(pcb,READY);
        push_proceso_cola_ready(pcb);

        log_info(logger, "## (%d) Toma el Mutex %s", pcb->pid, nombre);

    }
    else
    {
        queue_push(mutex->cola_bloqueados, pcb);
        
        recalcular_prioridad(get_pcb_por_id(mutex->pid_proceso_actual));

        pthread_mutex_unlock(&mutex_mutexes);

        log_info(logger, "## (%d) - Solicitó syscall: MUTEX_LOCK", pcb->pid);

        cambiar_estado_pcb(pcb, BLOCK);

        pthread_mutex_lock(&mutex_block);
        queue_push(cola_block, pcb);
        pthread_mutex_unlock(&mutex_block);

        liberar_cpu(cpu);
    }

    free(nombre);
    list_destroy_and_destroy_elements(valores, free);
}

void manejar_mutex_unlock(t_cpu *cpu)
{
    t_pcb *pcb = cpu->pcb_ejecutando;

    t_list *valores = recibir_paquete(cpu->socket_dispatch);
    char *nombre = strdup((char *)list_get(valores, 1));

    pthread_mutex_lock(&mutex_mutexes);

    t_mutex_kernel *mutex = buscar_mutex(nombre);

    if (mutex == NULL || mutex->pid_proceso_actual != pcb->pid)
    {
        pthread_mutex_unlock(&mutex_mutexes);
        log_error(logger, "PID %d intentó liberar mutex %s que no posee", pcb->pid, nombre);
        free(nombre);
        list_destroy_and_destroy_elements(valores, free);
        return;
    }

    log_info(logger, "## (%d) Libera el Mutex %s", pcb->pid, nombre);

    if (queue_is_empty(mutex->cola_bloqueados))
    {
        mutex->pid_proceso_actual = -1;
        //recalcular_prioridad(pcb); hace falta? si esta vacia significa que no bloquea ningun recurso.
    }
    else
    {
        t_pcb *desbloqueado = queue_pop(mutex->cola_bloqueados);
        mutex->pid_proceso_actual = desbloqueado->pid;

        list_remove_element(pcb->mutex_poseidos,mutex);

        recalcular_prioridad(pcb);

        cambiar_estado_pcb(desbloqueado, READY);

        push_cola_ready(desbloqueado);

        sem_post(&sem_procesos_ready);

        log_info(logger, "## (%d) Toma el Mutex %s", desbloqueado->pid, nombre);
    }

    pthread_mutex_unlock(&mutex_mutexes);

    free(nombre);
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

    for(int i = 0; i < list_size(pcb->mutexes_poseidos); i++)
    {
        t_mutex_kernel* mutex = list_get(pcb->mutexes_poseidos, i);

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
