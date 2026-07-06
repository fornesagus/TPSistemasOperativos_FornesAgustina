# include "kernel_instrucciones.h"
# include "kernel_memory.h"

/*

char* obtener_instruccion(int pid, int pc, t_log* logger) {
    // Aquí iría la lógica para obtener la instrucción correspondiente al PC recibido del CPU.
    t_programa* programa = dictionary_get(diccionario_programas, string_itoa(pid));
    if (programa == NULL) {
        log_error(logger, "No se encontró el programa con PID: %d", pid);
        return NULL;
    }
    if (pc < 0 || pc >= programa->cantidad) {
        log_error(logger, "PC fuera de rango para el proceso %d", pid);
        return NULL;
    }
    return (char*)list_get(programa->instrucciones, pc);
}
*/
void enviar_intruccion_a_cpu(int socket_cliente, t_log* logger, char* instruccion) {
    t_paquete* paquete = crear_paquete(2, crear_buffer()); //Código de operación para enviar instrucción al CPU //Revisar
    agregar_a_paquete(paquete, instruccion, strlen(instruccion) + 1); // +1 para incluir el carácter nulo de fin de cadena
    enviar_paquete(paquete, socket_cliente);
    destruir_paquete(paquete);
}

