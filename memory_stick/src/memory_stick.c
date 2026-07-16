#include "memory_stick.h"
// Memory Stick, después de conectarse a Kernel Memory, debe quedar esperando conexiones de CPUs para que estas le hagan pedidos de lectura/escritura

void recibir_datos_registro(int socket_km, t_memory_stick_datos *datos_stick)
{
    int cod_op = recibir_cod_op(socket_km);

    if (cod_op != OP_MS_REGISTER_RESP)
    {
        log_error(datos_stick->logger, "No se recibió registro correcto desde Kernel Memory");
        exit(EXIT_FAILURE);
    }

    t_list *paquete_data = recibir_paquete(socket_km);

    datos_stick->id = *((int *)list_get(paquete_data, 0));
    datos_stick->base_fisica = *((int *)list_get(paquete_data, 1));
    datos_stick->tamanio = *((int *)list_get(paquete_data, 2));

    list_destroy_and_destroy_elements(paquete_data, free);

    log_info(
        datos_stick->logger,
        "Memory Stick registrado - ID: %d - Base física: %d - Tamaño: %d",
        datos_stick->id,
        datos_stick->base_fisica,
        datos_stick->tamanio);
}

bool rango_valido(t_memory_stick_datos* datos_stick, int dir_fisica, int size){
    //ahora dir_fisica es global
    if (datos_stick == NULL) return false;
    if (size < 0) return false;

    int inicio_stick = datos_stick->base_fisica;
    int fin_stick = datos_stick->base_fisica + datos_stick->tamanio;

    if (dir_fisica < inicio_stick) return false;
    if (dir_fisica + size > fin_stick) return false;

    return true;
}

int calcular_offset_local(t_memory_stick_datos* datos_stick, int dir_fisica)
{
    return dir_fisica - datos_stick->base_fisica;
}


//=== WRITE ===
int atender_write_memory_stick(int socket, t_memory_stick_datos* datos_stick)
{
    t_list* paquete_data = recibir_paquete(socket);

    int dir_fisica = *((int*) list_get(paquete_data, 0));
    int size = *((int*) list_get(paquete_data, 1));
    void* datos = list_get(paquete_data, 2);

    if (!rango_valido(datos_stick, dir_fisica, size)){
        log_error(datos_stick->logger, "Escritura inválida - Dir: %d - Tamaño: %d - Tamaño Stick: %d",
            dir_fisica,
            size,
            datos_stick->tamanio
        );

        enviar_cod_op(socket, OP_MS_WRITE_FAIL);
        list_destroy_and_destroy_elements(paquete_data, free);
        return -1;
    }

    int offset_local = calcular_offset_local(datos_stick, dir_fisica);

    usleep(datos_stick->memory_delay * 1000);

    pthread_mutex_lock(&datos_stick->mutex_memoria);
    memcpy((char*)datos_stick->memoria + offset_local, datos, size);
    pthread_mutex_unlock(&datos_stick->mutex_memoria);

    log_info(datos_stick->logger, "## Escritura de %d bytes", size);

    enviar_cod_op(socket, OP_MS_WRITE_DONE);

    list_destroy_and_destroy_elements(paquete_data, free);
    return 0;
}

//=== READ ===
int atender_read_memory_stick(int socket, t_memory_stick_datos* datos_stick)
{
    t_list* paquete_data = recibir_paquete(socket);

    int dir_fisica = *((int*) list_get(paquete_data, 0));
    int size = *((int*) list_get(paquete_data, 1));

    if (!rango_valido(datos_stick, dir_fisica, size)){
        log_error(
            datos_stick->logger,
            "Lectura inválida - Dir: %d - Tamaño: %d - Tamaño Stick: %d",
            dir_fisica,
            size,
            datos_stick->tamanio
        );

        enviar_cod_op(socket, OP_MS_READ_FAIL);
        list_destroy_and_destroy_elements(paquete_data, free);
        return -1;
    }

    int offset_local = calcular_offset_local(datos_stick, dir_fisica);

    void* datos_leidos = malloc(size);

    usleep(datos_stick->memory_delay * 1000);
    
    pthread_mutex_lock(&datos_stick->mutex_memoria);
    memcpy(datos_leidos, (char*)datos_stick->memoria + offset_local, size);
    pthread_mutex_unlock(&datos_stick->mutex_memoria);

    log_info(datos_stick->logger, "## Lectura de %d bytes", size);

    t_paquete* respuesta = crear_paquete(OP_MS_READ_RESP, crear_buffer());
    agregar_a_paquete(respuesta, datos_leidos, size);
    enviar_paquete(respuesta, socket);
    destruir_paquete(respuesta);

    free(datos_leidos);
    list_destroy_and_destroy_elements(paquete_data, free);

    return 0;
}

void* atender_kernel_memory(void* args)
{
    t_ms_cliente_args* cliente_args = (t_ms_cliente_args*) args;

    int socket_cliente = cliente_args->socket_cliente;
    t_memory_stick_datos* datos_stick = cliente_args->datos_stick;

    while (1)
    {
        int cod_op = recibir_cod_op(socket_cliente);

        if (cod_op <= 0)
        {
            log_error(datos_stick->logger, "Kernel Memory se desconectó del Memory Stick");
            close(socket_cliente);
            free(cliente_args);
            return NULL;
        }

        switch (cod_op)
        {
            case OP_MS_WRITE_REQUEST:
                atender_write_memory_stick(socket_cliente, datos_stick);
                break;

            case OP_MS_READ_REQUEST:
                atender_read_memory_stick(socket_cliente, datos_stick);
                break;
            default:
                log_warning(datos_stick->logger, "Operación desconocida desde Kernel Memory: %d", cod_op);
                break;
        }
    }

    return NULL;
}

void* atender_cliente(void* args)
{
    t_ms_cliente_args* cliente_args = (t_ms_cliente_args*) args;

    int socket_cliente = cliente_args->socket_cliente;
    int modulo_cliente = cliente_args->modulo_cliente;
    t_memory_stick_datos* datos_stick = cliente_args->datos_stick;

    while (1)
    {
        int cod_op = recibir_cod_op(socket_cliente);

        if (cod_op <= 0)
        {
            log_error(datos_stick->logger, "Cliente desconectado de Memory Stick");
            close(socket_cliente);
            free(cliente_args);
            return NULL;
        }

        switch (cod_op)
        {
            case OP_MS_WRITE_REQUEST:
                atender_write_memory_stick(socket_cliente, datos_stick);
                break;

            case OP_MS_READ_REQUEST:
                atender_read_memory_stick(socket_cliente, datos_stick);
                break;
            default:
                log_warning(
                    datos_stick->logger,
                    "Operación desconocida desde módulo %d: %d",
                    modulo_cliente,
                    cod_op
                );
                break;
        }
    }

    return NULL;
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

    int memory_delay = config_get_int_value(config, "MEMORY_DELAY");

    t_memory_stick_datos *datos_stick = malloc(sizeof(t_memory_stick_datos));
    datos_stick->id = -1;
    datos_stick->base_fisica = 0;
    datos_stick->tamanio = tamanio;
    datos_stick->memory_delay = memory_delay; //
    datos_stick->memoria = memoria;
    datos_stick->logger = logger;

    pthread_mutex_init(&datos_stick->mutex_memoria, NULL);

    if (memoria == NULL)
    {
        log_error(logger, "No se pudo reservar memoria");
        return EXIT_FAILURE;
    }

    char *ip_memoria = config_get_string_value(config, "IP_KERNEL_MEMORY");
    char *puerto_memoria = config_get_string_value(config, "PUERTO_KERNEL_MEMORY");

    char *puerto_escucha = config_get_string_value(config, "PUERTO_ESCUCHA");
    char *ip_escucha = config_get_string_value(config, "IP_ESCUCHA"); // PARA CONEXIÓN CON CPU

    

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

    //Cuando se crea un Memory Stick, se "Registra" ante el KM
    t_paquete *paquete_registro = crear_paquete(OP_MS_REGISTER, crear_buffer());
    agregar_a_paquete(paquete_registro, ip_escucha, strlen(ip_escucha) + 1);
    agregar_a_paquete(paquete_registro, puerto_escucha, strlen(puerto_escucha) + 1);
    agregar_a_paquete(paquete_registro, &tamanio, sizeof(int));
    enviar_paquete(paquete_registro, conexion_memoria);
    destruir_paquete(paquete_registro);

    // Recibe rta del KM con los datos de su registro. Necesita conocer su base para funciones futuras
    recibir_datos_registro(conexion_memoria, datos_stick); 

    
    pthread_t hilo_kernel_memory;

    t_ms_cliente_args* args_km = malloc(sizeof(t_ms_cliente_args));
    args_km->socket_cliente = conexion_memoria;
    args_km->datos_stick = datos_stick;

    pthread_create(
        &hilo_kernel_memory,
        NULL,
        atender_kernel_memory,
        args_km
    );

    pthread_detach(hilo_kernel_memory);

    //PARA CPU
    int servidor = iniciar_servidor(logger, "MEMORY_STICK", NULL, puerto_escucha);

    if (servidor == -1)
    {
        log_error(logger, "No se pudo iniciar servidor de Memory Stick");
        return EXIT_FAILURE;
    }

    log_info(logger, "Memory Stick escuchando...");

    
    while (1)
    {
        int cliente = esperar_cliente(servidor, logger);

        if (cliente < 0)
        {
            log_error(logger, "Error aceptando cliente");
            continue;
        }

        int modulos_permitidos[] = {MODULE_CPU, MODULE_KERNEL_MEMORY};

        int modulo = handshake_servidor(cliente, logger, modulos_permitidos, 2);
//=========================================================================================================================
        if (modulo == MODULE_CPU)
        {   
            int cod_registro = recibir_cod_op(cliente);

            switch (cod_registro)
            {
            case OP_MS_REGISTER: {
                t_list* datos_cpu = recibir_paquete(cliente);
                int id_cpu = *((int*) list_get(datos_cpu, 0));

                log_info(logger, "## CPU %d Conectada", id_cpu);

                list_destroy_and_destroy_elements(datos_cpu, free);
                break;
            }
            case OP_MS_READ_REQUEST :{ //offset y cantidad a leer
                t_list* valores = recibir_paquete(cliente);
                int* offset = (int* )list_get(valores,0);
                int* tam_bytes = (int* )list_get(valores,1);
                void* datos_copiados = malloc(*tam_bytes);
                //offset -> comenzamos a copiar
                log_info(logger, "==## STICK_TAM: %d, offset: %d, cant bytes a copiar: %d##==",tamanio,*offset,*tam_bytes);
                memcpy(datos_copiados,memoria + *offset, *tam_bytes);

                t_paquete* paquete = crear_paquete(OP_MS_READ_RESP,crear_buffer());
                
                agregar_a_paquete(paquete,datos_copiados,*tam_bytes);
                enviar_paquete(paquete,cliente);
                log_info(logger,"==Se envio los datos de LECTURA a CPU==");
                destruir_paquete(paquete);
                free(datos_copiados);


                break;
            }
            case OP_MS_WRITE_REQUEST : {
                t_list* valores = recibir_paquete(cliente);
                int* offset = (int* )list_get(valores,0);
                int* tam_bytes = (int* )list_get(valores,1);
                void* contenido = list_get(valores,2);

                memcpy(memoria + *offset, contenido, *tam_bytes);
                t_paquete* paquete = crear_paquete(OP_MS_WRITE_DONE,crear_buffer());
                int confirmacion = 1;
                agregar_a_paquete(paquete,&confirmacion,sizeof(int));
                enviar_paquete(paquete,cliente);
                destruir_paquete(paquete);

                break;
            }
            default:{
                log_error(logger, "=CODIGO DE OPERACION DESCONOCIDO=");
                break;
            }
            }

        }
//=========================================================================================================================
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

        //READ / WRITE
        t_ms_cliente_args* args_cliente = malloc(sizeof(t_ms_cliente_args));

        args_cliente->socket_cliente = cliente;
        args_cliente->modulo_cliente = modulo;
        args_cliente->datos_stick = datos_stick;

        pthread_t hilo_cliente;

        pthread_create(
            &hilo_cliente,
            NULL,
            atender_cliente,
            args_cliente
        );

        pthread_detach(hilo_cliente);


    }

    free(memoria);
    liberar_conexion(conexion_memoria);
    log_destroy(logger);
    config_destroy(config);

    return EXIT_SUCCESS;
}