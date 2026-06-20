
#include "kernel_contexto.h"

void enviar_contexto_a_cpu(int socket_cliente, t_log* logger, t_exec_context* registros) {
    t_paquete* paquete = crear_paquete(3, crear_buffer());
    void* contexto= serializar_t_exec_context(registros);
    agregar_a_paquete(paquete, contexto, sizeof(t_exec_context));
    enviar_paquete(paquete, socket_cliente);
    destruir_paquete(paquete);
}

/*

t_exec_context* obtener_contexto_ejecucion(int pid, t_log* logger) {
    t_pcb_memoria* pcb = dictionary_get(diccionario_procesos, string_itoa(pid));

    if (pcb == NULL) {
        log_error(logger, "No se encontró el contexto para PID: %d", pid);
        return NULL;
    }

    return (pcb->contexto_exec);
}
*/

/*

void actualizar_contexto_ejecucion(int pid, t_exec_context* registros_actualizados, t_log* logger) {
    t_pcb_memoria* pcb = dictionary_get(diccionario_procesos, string_itoa(pid));

    if (pcb == NULL) {
        log_error(logger, "No se encontró el PCB para PID: %d", pid);
        return;
    }

    pcb->contexto_exec = registros_actualizados;

    log_info(logger, "Contexto actualizado para PID: %d", pid);
}
*/