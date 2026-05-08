#include "memory_stick.h"

int main(int argc, char* argv[]) {

    t_log* logger = log_create("memory_stick.log", "MEMORY_STICK", true, LOG_LEVEL_INFO);

    if(argc < 3) {
        log_error(logger, "Uso: ./memory_stick [config] [TAMANIO]");
        return EXIT_FAILURE;
    }

    t_config* config = config_create(argv[1]);

    if(config == NULL) {
        log_error(logger, "No se pudo leer el archivo de configuración");
        return EXIT_FAILURE;
    }

    
    int tamanio = atoi(argv[2]);
    void* memoria = malloc(tamanio);

    if(memoria == NULL){
        log_error(logger, "No se pudo reservar memoria");
        return EXIT_FAILURE;
    }


    char* ip_memoria = config_get_string_value(config, "IP_MEMORIA");
    char* puerto_memoria = config_get_string_value(config, "PUERTO_MEMORIA");
    char* puerto_escucha = config_get_string_value(config, "PUERTO_ESCUCHA");

    log_info(logger, "Iniciando Memory Stick...");

    
    // CONEXIÓN A KERNEL MEMORY


    int conexion_memoria = crear_conexion(ip_memoria, puerto_memoria, logger);

    if(conexion_memoria == -1) {
        log_error(logger, "No se pudo conectar a Kernel Memory");
        return EXIT_FAILURE;
    }

    log_info(logger, "## Conectado a Kernel Memory");

    if(!handshake_cliente(MODULE_MEMORY_STICK, conexion_memoria, logger, "Kernel Memory")) {
        log_error(logger, "Handshake rechazado");
        return EXIT_FAILURE;
    }

    //  PARA CPU
   
    int servidor = iniciar_servidor(logger, "MEMORY_STICK", NULL, puerto_escucha);

    if(servidor == -1){
        log_error(logger, "No se pudo iniciar servidor de Memory Stick");
        return EXIT_FAILURE;
    }

    log_info(logger, "Memory Stick escuchando...");

    // 
    while(1){
        int cliente = esperar_cliente(servidor, logger);

        if(cliente < 0){
            log_error(logger, "Error aceptando cliente");
            continue;
        }

        int modulos_permitidos[] = { MODULE_CPU, MODULE_KERNEL_MEMORY };

        int modulo = handshake_servidor(
            cliente,
            logger,
            modulos_permitidos,
            2
        );

        if(modulo == MODULE_CPU){
            log_info(logger, "CPU conectada a Memory Stick");
        }
        else if(modulo == MODULE_KERNEL_MEMORY){
            log_info(logger, "Kernel Memory conectado a Memory Stick");
        }
        else{
            log_error(logger, "Módulo no permitido");
            close(cliente);
            continue;
        }

        // acá después va  READ / WRITE
    }

    
    free(memoria);
    liberar_conexion(conexion_memoria);
    log_destroy(logger);
    config_destroy(config);

    return EXIT_SUCCESS;
}