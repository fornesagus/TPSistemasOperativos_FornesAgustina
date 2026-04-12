
#include "kernel_scheduler.h"
#include <commons/log.h>
#include <commons/config.h>

int main(int argc, char* argv[]) {

    t_log* logger = log_create("kernel_scheduler.log","KERNEL",1,LOG_LEVEL_INFO);

    t_config* config = config_create(argv[1]);

    char* ip_memoria = config_get_string_value(config,"IP_MEMORIA");
    char* puerto_memoria = config_get_string_value(config,"PUERTO_MEMORIA");
    char* puerto_kernel = config_get_string_value(config,"PUERTO_ESCUCHA");

    log_info(logger,"Iniciando  Kernel Scheduler");

    // conexión a memoria
    int conexion_memoria = crear_conexion(ip_memoria, puerto_memoria, logger);

    if(conexion_memoria == -1){
        log_error(logger,"No se pudo conectar a memoria");
        return EXIT_FAILURE;
    }

    log_info(logger,"Conectado a Kernel Memory");

    handshake_cliente(1, conexion_memoria, logger, "MEMORIA");

    // iniciar servidor para CPU
    int servidor = iniciar_servidor(logger,"KERNEL",NULL,puerto_kernel);

    log_info(logger,"Kernel Scheduler escuchando CPUs");

    int socket_cpu = esperar_cliente(servidor, logger);

    log_info(logger,"CPU conectada");

    handshake_servidor(socket_cpu, logger);

    terminar_programa(conexion_memoria, logger, config);

    return EXIT_SUCCESS;
}
