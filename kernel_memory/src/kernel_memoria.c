

#include "kernel_memoria.h"
int socket_cliente_scheduler; // Variable global para almacenar el socket del Kernel Scheduler


int base_fisica_global = 0; // Variable global para asignar la dirección física global a cada memoria conectada, se va incrementando a medida que se conectan memorias nuevas.

//int siguiente_id_stick_memory = 0; // Variable global para asignar IDs únicos a las memorias conectadas.


void agregar_memoria_a_lista(t_list* valores_paquete, t_log* logger, int socket_cliente) {
    int* cantidad_memoria= list_get(valores_paquete,0);
    t_memory_stick* memoria = malloc(sizeof(t_memory_stick));
    //seccion critica
    memoria->id = siguiente_id_stick_memory;
    siguiente_id_stick_memory++; 
    //seccion critica
    memoria->size_memoria = *cantidad_memoria;
    memoria->socket_conexion = socket_cliente;
    memoria->base_fisica = base_fisica_global;
    base_fisica_global += *cantidad_memoria; // Actualizamos la dirección física global para la próxima memoria que se conecte.

    list_add(lista_memorias, memoria); 
    log_info(logger, "Memoria agregada a la lista. Cantidad: %d", memoria->size_memoria);

    //avisamos al kernel_scheduler que se agregó una memoria nueva, para que pueda actualizar su información.
    t_paquete* paquete = crear_paquete(OP_KM_KS_NEW_STICK_MEMORY, crear_buffer()); //Código de operación para nuevo stick memory.
    agregar_a_paquete(paquete, cantidad_memoria, sizeof(int));
    enviar_paquete(paquete, socket_cliente_scheduler);
    destruir_paquete(paquete);
}