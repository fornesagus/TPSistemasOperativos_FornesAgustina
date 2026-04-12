#include "kernel_memory.h"
#include <commons/log.h>
#include <commons/config.h>

int main(int argc, char* argv[]) {

    //logs y config

    t_log* logger = log_create("kernel_memory.log", "MEMORY", 1, LOG_LEVEL_INFO);

    t_config* config = config_create(argv[1]);

    char* puerto = config_get_string_value(config, "PUERTO_MEMORIA");

    log_info(logger, "Iniciando Kernel Memory");

    // iniciar servidor
    int servidor = iniciar_servidor(logger, "MEMORIA", NULL, puerto);

    if(servidor == -1){
        log_error(logger, "Error iniciando servidor de memoria");
        return EXIT_FAILURE;
    }

    log_info(logger, "Kernel Memory listo para recibir conexiones");

    while(1){

        int socket_cliente = esperar_cliente(servidor, logger);

        log_info(logger, "Cliente conectado a memoria");

        int tipo = handshake_servidor(socket_cliente, logger);

        if(tipo != -1){
            log_info(logger, "Handshake exitoso con cliente");
        }

    }

    terminar_programa(servidor, logger, config);

    return EXIT_SUCCESS;
}