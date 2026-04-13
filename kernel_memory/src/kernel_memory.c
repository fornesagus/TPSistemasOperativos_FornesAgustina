#include "kernel_memory.h"

int modulos_permitidos[] = {MODULE_MEMORY_STICK, MODULE_SWAP, MODULE_KERNEL_SCHEDULER};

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

        atender_cliente(socket_cliente, logger);//hacer mediante hilos para atender a cada cliente y no bloquear el servidor principal

        

    }

    terminar_programa(servidor, logger, config);

    return EXIT_SUCCESS;
}

void* atender_cliente(int socket_cliente, t_log* logger) {
    // Aquí se implementaría la lógica para atender al cliente


    log_info(logger, "Cliente conectado");


    // Realizar el handshake para determinar el tipo de módulo que se ha conectado.
    int tipo_modulo = handshake_servidor(socket_cliente, logger, modulos_permitidos, sizeof(modulos_permitidos)/sizeof(int));

    if(tipo_modulo == -1){
        log_error(logger, "Handshake fallido. Tipo de módulo no permitido o error en la comunicación.");
        continue;
        
    }

    log_info(logger, "Handshake exitoso");

    log_info(logger, "Atendiendo al cliente de tipo %s...", get_nombre_modulo(tipo_modulo)); //agregar funcion para convertir el tipo_modulo a string para mejor legibilidad
    switch (tipo_modulo)
    {
    case MODULE_KERNEL_SCHEDULER:
        //crear hilo para atender al cliente del scheduler
        break;
    case MODULE_MEMORY_STICK:
        //crear hilo para atender a los clientes de memoria
        break;
    case MODULE_SWAP:
        //crear hilo para atender al cliente de swap
        break;

    default:
        break;
    }
    return 0;
}