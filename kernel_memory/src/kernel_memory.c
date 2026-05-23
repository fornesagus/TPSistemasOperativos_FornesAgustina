#include "kernel_memory.h"
#include "kernel_conexiones.h"
#include "kernel_memoria.h"
t_list* lista_memorias; // Lista para almacenar las memorias conectadas
t_dictionary* diccionario_procesos; // Diccionario para almacenar los "PCB" de los procesos en memoria, con el PID como clave.
t_dictionary* diccionario_programas; // Diccionario para almacenar las instrucciones de cada proceso, con el PID como clave.
t_dictionary* diccionario_instrucciones;


char* PATH_BASE;


int main(int argc, char* argv[]) {

    if(argc < 2){
        printf("Uso: %s <config>\n", argv[0]);
        return EXIT_FAILURE;
    }

    t_log* logger = log_create("kernel_memory.log", "KERNEL_MEMORY", 1, LOG_LEVEL_INFO); //Revisar si se hace global o no el logger.

    t_config* config = config_create(argv[1]);

    char* puerto = config_get_string_value(config, "PUERTO_ESCUCHA");
    PATH_BASE = config_get_string_value(config, "PATH_BASE"); //revisar

    log_info(logger, "Iniciando Kernel Memory");

    int servidor = iniciar_servidor(logger, "MEMORIA", NULL, puerto);

    if(servidor == -1){
        log_error(logger, "Error iniciando servidor de memoria");
        return EXIT_FAILURE;
    }

    log_info(logger, "Kernel Memory listo para recibir conexiones");

    lista_memorias = list_create();

    diccionario_procesos = dictionary_create();
    diccionario_programas = dictionary_create();
    diccionario_instrucciones = dictionary_create();

    while(1){

        int socket_cliente = esperar_cliente(servidor, logger);

        if(socket_cliente < 0) {
            log_error(logger, "Error aceptando cliente");
            continue;
        }

        atender_cliente(socket_cliente, logger);
    }

    terminar_programa(servidor, logger, config);

    return EXIT_SUCCESS;
}

