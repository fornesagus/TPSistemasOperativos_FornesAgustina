#include <stdio.h>
#include <stdlib.h>
#include <commons/log.h>
#include <commons/config.h>
#include "sockets.h"

int main(int argc, char* argv[]) {
<<<<<<< HEAD

    if(argc < 2){
        printf("Uso: ./cpu [config]\n");
        return EXIT_FAILURE;
    }

    // Logger
    t_log* logger = log_create("cpu.log", "CPU", 1, LOG_LEVEL_INFO);

    // Leer config
    t_config* config = config_create(argv[1]);

    char* ip_memoria = config_get_string_value(config, "IP_MEMORIA");
    char* puerto_memoria = config_get_string_value(config, "PUERTO_MEMORIA");
    char* puerto_cpu = config_get_string_value(config, "PUERTO_CPU");

    log_info(logger, "Iniciando CPU...");

    // Conexión a memoria
    int conexion_memoria = crear_conexion(ip_memoria, puerto_memoria);

    if(conexion_memoria == -1){
        log_error(logger, "No se pudo conectar a Kernel Memory");
        return EXIT_FAILURE;
    }

    log_info(logger, "## Conectado a Kernel Memory");

    // Servidor para Kernel Scheduler
    int servidor_cpu = iniciar_servidor(puerto_cpu);

    log_info(logger, "CPU esperando conexión del Kernel Scheduler...");

    int conexion_kernel = esperar_cliente(servidor_cpu);

    log_info(logger, "## Kernel Scheduler conectado a CPU");

    while(1){
        sleep(10);
    }

    config_destroy(config);
    log_destroy(logger);

    return EXIT_SUCCESS;
}
=======
    saludar("cpu");
    return 0;
}





>>>>>>> utils
