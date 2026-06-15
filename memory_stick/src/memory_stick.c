#include "memory_stick.h"
// Memory Stick, después de conectarse a Kernel Memory, debe quedar esperando conexiones de CPUs para que estas le hagan pedidos de lectura/escritura

void recibir_datos_registro(int socket_km, t_memory_stick_runtime *runtime)
{
    int cod_op = recibir_cod_op(socket_km);

    if (cod_op != OP_KM_MS_REGISTER_RESP)
    {
        log_error(runtime->logger, "No se recibió registro correcto desde Kernel Memory");
        exit(EXIT_FAILURE);
    }

    t_list *paquete_data = recibir_paquete(socket_km);

    runtime->id = *((int *)list_get(paquete_data, 0));
    runtime->base_fisica = *((int *)list_get(paquete_data, 1));
    runtime->tamanio = *((int *)list_get(paquete_data, 2));

    list_destroy_and_destroy_elements(paquete_data, free);

    log_info(
        runtime->logger,
        "Memory Stick registrado - ID: %d - Base física: %d - Tamaño: %d",
        runtime->id,
        runtime->base_fisica,
        runtime->tamanio);
}

int main(int argc, char *argv[])
{

    t_log *logger = log_create("memory_stick.log", "MEMORY_STICK", true, LOG_LEVEL_INFO);

    if (argc < 3)
    {
        log_error(logger, "Uso: ./memory_stick [config] [TAMANIO]");
        return EXIT_FAILURE;
    }

    t_config *config = config_create(argv[1]);

    if (config == NULL)
    {
        log_error(logger, "No se pudo leer el archivo de configuración");
        return EXIT_FAILURE;
    }

    int tamanio = atoi(argv[2]);
    void *memoria = malloc(tamanio); // reserva memoria

    t_memory_stick_runtime *runtime = malloc(sizeof(t_memory_stick_runtime));
    // ver de cambiar nombre
    runtime->id = -1;
    runtime->base_fisica = 0;
    runtime->tamanio = tamanio;
    runtime->memory_delay = memory_delay; //
    runtime->memoria = memoria;
    runtime->logger = logger;

    pthread_mutex_init(&runtime->mutex_memoria, NULL);

    if (memoria == NULL)
    {
        log_error(logger, "No se pudo reservar memoria");
        return EXIT_FAILURE;
    }

    char *ip_memoria = config_get_string_value(config, "IP_MEMORIA");
    char *puerto_memoria = config_get_string_value(config, "PUERTO_MEMORIA");
    char *puerto_escucha = config_get_string_value(config, "PUERTO_ESCUCHA");
    int memory_delay = config_get_int_value(config, "MEMORY_DELAY");

    log_info(logger, "Iniciando Memory Stick...");

    // CONEXIÓN A KERNEL MEMORY
    int conexion_memoria = crear_conexion(ip_memoria, puerto_memoria, logger);

    if (conexion_memoria == -1)
    {
        log_error(logger, "No se pudo conectar a Kernel Memory");
        return EXIT_FAILURE;
    }

    log_info(logger, "## Conectado a Kernel Memory");

    if (!handshake_cliente(MODULE_MEMORY_STICK, conexion_memoria, logger, "Kernel Memory"))
    {
        log_error(logger, "Handshake rechazado");
        return EXIT_FAILURE;
    }

    // le envia su tamaño al KM
    t_paquete *paquete_size = crear_paquete(OP_MS_KM_SIZE, crear_buffer());
    agregar_a_paquete(paquete_size, &tamanio, sizeof(int));
    enviar_paquete(paquete_size, conexion_memoria);
    destruir_paquete(paquete_size);

    // Recibe rta del KM con los datos de su registro. Necesita conocer su base para funciones futuras
    recibir_datos_registro(conexion_memoria, runtime); // Runtime??

    //
    pthread_t hilo_kernel_memory;

    t_ms_cliente_args* args_km = malloc(sizeof(t_ms_cliente_args));
    args_km->socket_cliente = conexion_memoria;
    args_km->runtime = runtime;

    pthread_create(
        &hilo_kernel_memory,
        NULL,
        atender_kernel_memory_en_memory_stick,
        args_km
    );

    pthread_detach(hilo_kernel_memory);

    //  PARA CPU
    int servidor = iniciar_servidor(logger, "MEMORY_STICK", NULL, puerto_escucha);

    if (servidor == -1)
    {
        log_error(logger, "No se pudo iniciar servidor de Memory Stick");
        return EXIT_FAILURE;
    }

    log_info(logger, "Memory Stick escuchando...");

    //
    while (1)
    {
        int cliente = esperar_cliente(servidor, logger);

        if (cliente < 0)
        {
            log_error(logger, "Error aceptando cliente");
            continue;
        }

        int modulos_permitidos[] = {MODULE_CPU, MODULE_KERNEL_MEMORY};

        int modulo = handshake_servidor(
            cliente,
            logger,
            modulos_permitidos,
            2);

        if (modulo == MODULE_CPU)
        {
            log_info(logger, "CPU conectada a Memory Stick");
        }
        else if (modulo == MODULE_KERNEL_MEMORY)
        {
            log_info(logger, "Kernel Memory conectado a Memory Stick");
        }
        else
        {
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