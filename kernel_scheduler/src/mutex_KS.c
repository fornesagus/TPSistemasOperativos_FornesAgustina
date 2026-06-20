#include "mutex_KS.h"
#include "kernel_scheduler.h"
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



