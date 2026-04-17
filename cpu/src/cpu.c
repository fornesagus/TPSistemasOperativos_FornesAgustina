#include "cpu.h"

int main(int argc, char* argv[]) {

    if(argc < 2){
        printf("Uso: ./cpu [config]\n");
        return EXIT_FAILURE;
    }

    t_log* logger = log_create("cpu.log", "CPU", 1, LOG_LEVEL_INFO);
    t_config* config = config_create(argv[1]);

    char* ip_memoria = config_get_string_value(config, "IP_MEMORIA");
    char* puerto_memoria = config_get_string_value(config, "PUERTO_MEMORIA");

    char* ip_kernel = config_get_string_value(config, "IP_KERNEL");
    char* puerto_kernel = config_get_string_value(config, "PUERTO_KERNEL");

    char* ip_memorystick = config_get_string_value(config, "IP_MEMORY_STICK");
    char* puerto_memorystick = config_get_string_value(config, "PUERTO_MEMORY_STICK");

    log_info(logger, "Iniciando CPU...");

    // conexión a memoria
    int conexion_memoria = crear_conexion(ip_memoria, puerto_memoria, logger);

    if(conexion_memoria == -1){
        log_error(logger, "No se pudo conectar a memoria");
        return EXIT_FAILURE;
    }

    log_info(logger, "Conectado a Kernel Memory");

    handshake_cliente(MODULE_CPU, conexion_memoria, logger, "Kernel Memory");

    // conexión a kernel scheduler
    int conexion_kernel = crear_conexion(ip_kernel, puerto_kernel, logger);

    if(conexion_kernel == -1){
        log_error(logger, "No se pudo conectar a Kernel Scheduler");
        return EXIT_FAILURE;
    }

    log_info(logger, "Conectado a Kernel Scheduler");

    handshake_cliente(MODULE_CPU, conexion_kernel, logger, "Kernel Scheduler");
    
    // conexion a memory_stick

    int conexion_memorystick = crear_conexion(ip_memorystick, puerto_memorystick, logger);

if(conexion_memorystick == -1){
    log_error(logger, "No se pudo conectar a Memory Stick");
    return EXIT_FAILURE;
}

log_info(logger, "Conectado a Memory Stick");

handshake_cliente(MODULE_CPU, conexion_memorystick, logger, "Memory Stick");


    while(1){
        sleep(5);
    }

    config_destroy(config);
    log_destroy(logger);

    return EXIT_SUCCESS;
}