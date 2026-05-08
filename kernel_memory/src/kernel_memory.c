#include "kernel_memory.h"

int modulos_permitidos[] = {MODULE_MEMORY_STICK, MODULE_SWAP, MODULE_KERNEL_SCHEDULER,MODULE_CPU};

int atender_cliente(int socket_cliente, t_log* logger);


void* atender_kernel_scheduler(void* args);
void* atender_memory_stick(void* args);
void* atender_swap(void* args);
void* atender_cpu(void* args);

int main(int argc, char* argv[]) {

    if(argc < 2){
        printf("Uso: %s <config>\n", argv[0]);
        return EXIT_FAILURE;
    }

    t_log* logger = log_create("kernel_memory.log", "KERNEL_MEMORY", 1, LOG_LEVEL_INFO);

    t_config* config = config_create(argv[1]);

    char* puerto = config_get_string_value(config, "PUERTO_ESCUCHA");

    log_info(logger, "Iniciando Kernel Memory");

    int servidor = iniciar_servidor(logger, "MEMORIA", NULL, puerto);

    if(servidor == -1){
        log_error(logger, "Error iniciando servidor de memoria");
        return EXIT_FAILURE;
    }

    log_info(logger, "Kernel Memory listo para recibir conexiones");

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


int atender_cliente(int socket_cliente, t_log* logger) {

    // 1. Handshake: identifica y valida módulo
    int tipo_modulo = handshake_servidor(socket_cliente, logger, modulos_permitidos, sizeof(modulos_permitidos) / sizeof(int));

    if (tipo_modulo == -1) {
        log_error(logger, "Handshake fallido. Módulo no permitido o error de comunicación.");
        close(socket_cliente);
        return -1;
    }

    log_info(logger, "Handshake exitoso");
    log_info(logger, "Atendiendo cliente: %s", get_nombre_modulo(tipo_modulo));

    // 2. Reservar argumentos del hilo
    t_cliente_args* args = malloc(sizeof(t_cliente_args));
    if (args == NULL) {
        log_error(logger, "Error reservando memoria para hilo de cliente");
        close(socket_cliente);
        return -1;
    }

    args->socket_cliente = socket_cliente;
    args->logger = logger;

    // 3. Variable local del hilo
    pthread_t hilo;

    int rc;

    // 4. Crear hilo según tipo de módulo
    switch (tipo_modulo) {

        case MODULE_KERNEL_SCHEDULER:
            rc = pthread_create(&hilo, NULL, atender_kernel_scheduler, args);
            break;

        case MODULE_MEMORY_STICK:
            rc = pthread_create(&hilo, NULL, atender_memory_stick, args);
            break;

        case MODULE_SWAP:
            rc = pthread_create(&hilo, NULL, atender_swap, args);
            break;

        case MODULE_CPU:
            rc= pthread_create(&hilo, NULL, atender_cpu, args);
            break;
        default:
            log_warning(logger, "Módulo desconocido: %d", tipo_modulo);
            close(socket_cliente);
            free(args);
            return -1;
    }

    // 5. Validar creación del hilo
    if (rc != 0) {
        log_error(logger, "Error creando hilo para cliente");
        close(socket_cliente);
        free(args);
        return -1;
    }

    // 6. Desacoplar hilo (no hacemos join)
    pthread_detach(hilo);

    return 0;
}

void* atender_kernel_scheduler(void* args) {
    t_cliente_args* cliente_args = (t_cliente_args*) args;
    int socket_cliente = cliente_args->socket_cliente;
    t_log* logger = cliente_args->logger;

    // log_info(logger, "Atendiendo al Kernel Scheduler..."); REDUNDANTE ****************

    // Aquí iría la lógica específica para manejar las solicitudes del Kernel Scheduler.

    //------------------------

    log_info(logger, "Finalizando atención al Kernel Scheduler.");
    close(socket_cliente);
    free(cliente_args);
    return NULL;
}

void* atender_memory_stick(void* args) {
    t_cliente_args* cliente_args = (t_cliente_args*) args;
    int socket_cliente = cliente_args->socket_cliente;
    t_log* logger = cliente_args->logger;

    // log_info(logger, "Atendiendo al Memory Stick...");********

    // Aquí iría la lógica específica para manejar las solicitudes del Kernel Scheduler.

    //------------------------

    log_info(logger, "Finalizando atención al Memory Stick.");
    close(socket_cliente);
    free(cliente_args);
    return NULL;
}

void* atender_swap(void* args) {
    t_cliente_args* cliente_args = (t_cliente_args*) args;
    int socket_cliente = cliente_args->socket_cliente;
    t_log* logger = cliente_args->logger;

    /// log_info(logger, "Atendiendo al Swap...");************ no hace falkta creo

    // Aquí iría la lógica específica para manejar las solicitudes del Kernel Scheduler.

    //------------------------

    log_info(logger, "Finalizando atención al Swap.");
    close(socket_cliente);
    free(cliente_args);
    return NULL;
}

void* atender_cpu(void* args) {
    t_cliente_args* cliente_args = (t_cliente_args*) args;
    int socket_cliente = cliente_args->socket_cliente;
    t_log* logger = cliente_args->logger;

    /// log_info(logger, "Atendiendo al cpu..."); **********

    // Aquí iría la lógica específica para manejar las solicitudes del Kernel Scheduler.

    //------------------------

    log_info(logger, "Finalizando atención al cpu.");
    close(socket_cliente);
    free(cliente_args);
    return NULL;
}