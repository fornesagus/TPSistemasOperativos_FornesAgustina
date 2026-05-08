#include "io.h"

int main(int argc, char* argv[]) {


    t_log* logger = log_create("io.log", "IO", true, LOG_LEVEL_INFO);

    if(argc < 2) {
        log_error(logger, "Falta archivo de configuración");
        return EXIT_FAILURE;
    }

    t_config* config = config_create(argv[1]);

    char* ip_kernel = config_get_string_value(config, "IP_KERNEL");
    char* puerto_kernel = config_get_string_value(config, "PUERTO_KERNEL");

    log_info(logger, "Iniciando IO...");

    // Conexión al scheduler (kernel)
    int conexion_kernel = crear_conexion(ip_kernel, puerto_kernel, logger);

    if(conexion_kernel == -1) {
        log_error(logger, "No se pudo conectar a Kernel Scheduler");
        return EXIT_FAILURE;
    }

    log_info(logger, "Conectado a Kernel Scheduler");

    if(!handshake_cliente(MODULE_IO, conexion_kernel, logger, "Kernel Scheduler")) {
    log_error(logger, "Handshake rechazado");
    return EXIT_FAILURE;
}

    // Loop de espera
    while(1) {
        log_info(logger, "Esperando operaciones de IO...");
        sleep(100);
    

        // agregar codigo para recibir operaciones 
    }


    liberar_conexion(conexion_kernel);
    log_destroy(logger);
    config_destroy(config);

    return EXIT_SUCCESS;
}