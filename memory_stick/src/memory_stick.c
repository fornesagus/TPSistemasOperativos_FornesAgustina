#include "memory_stick.h"

void* memoria;
int tamanio_memoria;
int memory_delay;
t_log* logger;
pthread_mutex_t mutex_memoria = PTHREAD_MUTEX_INITIALIZER;

int main(int argc, char* argv[]) {

   logger = log_create("memory_stick.log", "MEMORY_STICK", true, LOG_LEVEL_INFO);


    if(argc < 3) {
        log_error(logger, "Uso: ./memory_stick [config] [TAMANIO]");
        return EXIT_FAILURE;
    }

    t_config* config = config_create(argv[1]);

    if(config == NULL) {
        log_error(logger, "No se pudo leer el archivo de configuración");
        return EXIT_FAILURE;
    }

    memory_delay = config_get_int_value(config, "MEMORY_DELAY"); //  tiempo que se debe esperar antes de contestar (lectura / escritura)

    tamanio_memoria = atoi(argv[2]);
    memoria = malloc(tamanio_memoria);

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


    t_paquete* paquete = crear_paquete( OP_MS_KM_SIZE,crear_buffer());

    agregar_a_paquete( paquete, &tamanio_memoria,sizeof(int));
    enviar_paquete ( paquete,conexion_memoria);
    destruir_paquete(paquete);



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
    
    //HILO PARA ATENDER ESA CONEXION

    int* socket_hilo = malloc(sizeof(int));
    *socket_hilo = cliente;

    pthread_t hilo;

    pthread_create(
        &hilo,
        NULL,
        atender_cliente,
        socket_hilo
    );

    pthread_detach(hilo);
}

    
    free(memoria);
    liberar_conexion(conexion_memoria);
    log_destroy(logger);
    config_destroy(config);

    return EXIT_SUCCESS;
}


void* atender_cliente(void* arg)
{
    int socket_cliente = *((int*)arg);
    free(arg);

    while(1)
    {
        int cod_op = recibir_cod_op(socket_cliente);

        if(cod_op <= 0)
        {
            close(socket_cliente);
            return NULL;
        }

        switch(cod_op)
        {
            case OP_KS_KM_READ:
                atender_read(socket_cliente);
                break;

            case OP_KS_KM_WRITE:
                atender_write(socket_cliente);
                break;

            default:
                break;
        }
    }
}


void atender_read(int socket_cliente)
{
    usleep(memory_delay * 1000);

    t_list* valores = recibir_paquete(socket_cliente);
    int direccion = *((int*) list_get(valores, 0));
    int tamanio = *((int*) list_get(valores, 1));

    if(direccion < 0 || direccion + tamanio > tamanio_memoria)
{


    log_error(logger, "Lectura fuera de rango");
    list_destroy_and_destroy_elements(valores, free);

    return;
}


    t_paquete* respuesta =
    crear_paquete(OP_KM_KS_READ_RESP, crear_buffer());

    pthread_mutex_lock(&mutex_memoria); // para que los hilos no  escriban/ lean sobre el mismo espacio de memoria
    agregar_a_paquete(respuesta,(char*)memoria + direccion,tamanio);
    pthread_mutex_unlock(&mutex_memoria);
    enviar_paquete(respuesta, socket_cliente);

    destruir_paquete(respuesta);

    list_destroy_and_destroy_elements(valores, free);

    log_info(logger, "## Lectura de %d bytes",tamanio);
}


void atender_write(int socket_cliente)
{
    usleep(memory_delay * 1000);

    t_list* valores = recibir_paquete(socket_cliente);

    int direccion = *((int*) list_get(valores, 0));
    int tamanio_datos = *((int*) list_get(valores, 1));
    void* datos = list_get(valores, 2);



    if(direccion < 0 || direccion + tamanio_datos > tamanio_memoria)
    {
    

    log_error(logger, "Escritura fuera de rango");
    list_destroy_and_destroy_elements(valores, free);
    return;
    }

    pthread_mutex_lock(&mutex_memoria);
    memcpy((char*)memoria + direccion,datos,tamanio_datos);
    pthread_mutex_unlock(&mutex_memoria);
    t_paquete* respuesta = crear_paquete(OP_KM_KS_WRITE_DONE,crear_buffer());
    enviar_paquete(respuesta, socket_cliente);
    destruir_paquete(respuesta);
    list_destroy_and_destroy_elements(valores, free);

    log_info(logger,"## Escritura de %d bytes",tamanio_datos);
}