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


void agregar_instrucciones_a_diccionario(int pid, char* path_instrucciones, t_log* logger) {
    // Aquí iría la lógica para leer el archivo de instrucciones a partir del path recibido, y agregar la lista de instrucciones al diccionario de instrucciones, con el PID como clave.
    t_programa* programa = malloc(sizeof(t_programa));
    programa->instrucciones = list_create();
    programa->cantidad = 0;

    // CREADO POR IA, REVISAR---------------------------
    FILE* archivo = fopen(path_instrucciones, "r");
    if (archivo == NULL) {
        log_error(logger, "No se pudo abrir el archivo de instrucciones: %s", path_instrucciones);
        dictionary_put(diccionario_programas, string_itoa(pid), programa);
        return;
    }

    char buffer[256];
    while (fgets(buffer, sizeof(buffer), archivo) != NULL) {
        size_t len = strlen(buffer);
        if (len > 0 && buffer[len - 1] == '\n') {
            buffer[len - 1] = '\0';
        }
        char* instruccion = strdup(buffer);
        if (instruccion == NULL) {
            log_error(logger, "No se pudo asignar memoria para una instrucción del proceso %d", pid);
            fclose(archivo);
            dictionary_put(diccionario_programas, string_itoa(pid), programa);
            return;
        }
        list_add(programa->instrucciones, instruccion);
        programa->cantidad++;
    }
    // FIN CREADO POR IA, REVISAR-------------------------
    fclose(archivo);
    dictionary_put(diccionario_programas, string_itoa(pid), programa); //preguntar
    log_info(logger, "Se agregaron %d instrucciones del proceso %d al diccionario", programa->cantidad, pid);
}