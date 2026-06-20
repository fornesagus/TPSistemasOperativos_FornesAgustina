#include "mutex_KS.h"
#include "kernel_scheduler.h"
#include "planificacion.h"
#include "syscalls.h"
#include <stdlib.h>
#include <string.h>
// REVISAR ESTAS FUNCIONES DE MUTEX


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
