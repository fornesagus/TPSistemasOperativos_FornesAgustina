#include "swap.h"

int main(int argc, char* argv[]) {

    t_log* logger = log_create("swap.log", "SWAP", true, LOG_LEVEL_INFO);

    if(argc < 2) {
        log_error(logger, "Falta archivo de configuración");
        return EXIT_FAILURE;
    }

    t_config* config = config_create(argv[1]);

    char* ip_memoria = config_get_string_value(config, "IP_MEMORIA");
    char* puerto_memoria = config_get_string_value(config, "PUERTO_MEMORIA");

    log_info(logger, "Iniciando SWAP...");

    int conexion_memoria = crear_conexion(ip_memoria, puerto_memoria, logger);

    if(conexion_memoria == -1) {
        log_error(logger, "No se pudo conectar a Kernel Memory");
        return EXIT_FAILURE;
    }

    log_info(logger, "## Conectado a Kernel Memory");
    

if(!handshake_cliente(MODULE_SWAP, conexion_memoria, logger, "Kernel memory")) {
    log_error(logger, "Handshake rechazado");
    return EXIT_FAILURE;
}

    // Loop 
    while(1) {
        log_info(logger, "Esperando operaciones de SWAP...");
        sleep(100);
    }

    liberar_conexion(conexion_memoria);
    log_destroy(logger);
    config_destroy(config);

    return EXIT_SUCCESS;
}
