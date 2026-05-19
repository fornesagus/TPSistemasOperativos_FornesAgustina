#include "swap.h"

int SIZE_BLOCK;
int SIZE_SWAP;
char* PATH_SWAP;
int SOCKET_CONEXION_MEMORIA;
pthread_mutex_t* locks;  // array de locks

t_log* logger;

int main(int argc, char* argv[]) {

    logger = log_create("swap.log", "SWAP", true, LOG_LEVEL_INFO);

    if(argc < 2) {
        log_error(logger, "Falta archivo de configuración");
        return EXIT_FAILURE;
    }

    t_config* config = config_create(argv[1]);

    char* ip_memoria = config_get_string_value(config, "IP_MEMORIA");
    char* puerto_memoria = config_get_string_value(config, "PUERTO_MEMORIA");
    PATH_SWAP = config_get_string_value(config, "SWAP_FILE_PATH");
    SIZE_BLOCK = config_get_int_value(config, "BLOCK_SIZE");
    SIZE_SWAP = config_get_int_value(config, "SWAP_FILE_SIZE");
    


    log_info(logger, "Iniciando SWAP...");

    SOCKET_CONEXION_MEMORIA = crear_conexion(ip_memoria, puerto_memoria, logger);

    if(SOCKET_CONEXION_MEMORIA == -1) {
        log_error(logger, "No se pudo conectar a Kernel Memory");
        return EXIT_FAILURE;
    }

    log_info(logger, "## Conectado a Kernel Memory");
    

    if(!handshake_cliente(MODULE_SWAP, SOCKET_CONEXION_MEMORIA, logger, "Kernel memory")) {
        log_error(logger, "Handshake rechazado");
        return EXIT_FAILURE;
    }

    //Incializar array de locks
    locks = malloc(sizeof(pthread_mutex_t) * (SIZE_SWAP / SIZE_BLOCK));
    for(int i = 0; i < (SIZE_SWAP / SIZE_BLOCK); i++) {
        pthread_mutex_init(&locks[i], NULL);
    }

    //iniciar swap (crear archivo de swap del tamaño indicado)
    FILE* swap_file = fopen(PATH_SWAP, "wb");
    if(swap_file == NULL) {
        log_error(logger, "No se pudo crear el archivo de swap");
        return EXIT_FAILURE;
    }
    fseek(swap_file, SIZE_SWAP - 1, SEEK_SET);
    fputc('\0', swap_file);
    fclose(swap_file);

    //informar a memoria tamaño de bloque y el tamaño total.

    t_paquete* paquete = crear_paquete(OP_SW_KM_SWAP_INIT, crear_buffer());
    agregar_a_paquete(paquete, &SIZE_BLOCK, sizeof(int));
    agregar_a_paquete(paquete, &SIZE_SWAP, sizeof(int));
    enviar_paquete(paquete, SOCKET_CONEXION_MEMORIA);
    destruir_paquete(paquete);


    int rc;

    // Loop 
    while(1) {
        int cod_op = recibir_cod_op(SOCKET_CONEXION_MEMORIA);

        switch (cod_op)
        {
        case OP_KM_SW_LECTURA_BLOQUE: //lectura de bloque
            {
                t_list* valores_paquete = recibir_paquete(SOCKET_CONEXION_MEMORIA);
                pthread_t thread_leer;
                rc = pthread_create(&thread_leer, NULL, leer_bloque, valores_paquete);
            }
            break;

        
        case OP_KM_SW_ESCRITURA_BLOQUE://escritura de bloque
            {
                t_list* valores_paquete = recibir_paquete(SOCKET_CONEXION_MEMORIA);
                pthread_t thread_escribir;
                rc = pthread_create(&thread_escribir, NULL, escribir_bloque, valores_paquete);
            }
            
            break;
        default:
            break;
        }
        if(rc != 0) {
            log_error(logger, "Error al crear hilo: %s", strerror(rc));
        }

        log_info(logger, "Esperando operaciones de SWAP...");
        sleep(100);
    }

    liberar_conexion(SOCKET_CONEXION_MEMORIA);
    log_destroy(logger);
    config_destroy(config);

    return EXIT_SUCCESS;
}


//IMplementar con mutex para evitar condiciones de carrera en la lectura y escritura de bloques
void* leer_bloque(void* args) {
   /*  t_list* valores = (t_list*) args;
    int bloque = *(int*)list_get(valores, 0);
    void* buffer = malloc(SIZE_BLOCK);

    pthread_mutex_lock(&locks[bloque]);

    FILE* swap_file = fopen(PATH_SWAP, "rb");
    fseek(swap_file, bloque * SIZE_BLOCK, SEEK_SET);
    fread(buffer, SIZE_BLOCK, 1, swap_file);
    fclose(swap_file);

    pthread_mutex_unlock(&locks[bloque]);

    list_destroy_and_destroy_elements(valores, free); // liberar la lista y sus elementos
 */

    
    //Enviar bloque leído a memoria
    void* buffer = malloc(SIZE_BLOCK); //eliminar al descomentar el código de lectura real
    int bloque=1; //eliminar al descomentar el código de lectura real
    t_paquete* paquete = crear_paquete(OP_SW_KM_LECTURA_BLOQUE_RESP, crear_buffer());
    agregar_a_paquete(paquete, buffer, SIZE_BLOCK);
    enviar_paquete(paquete, SOCKET_CONEXION_MEMORIA);
    destruir_paquete(paquete);

    log_info(logger, "## Lectura del bloque: <%d>", bloque);

    
    free(buffer);
    return NULL;
}


//IMplementar con mutex para evitar condiciones de carrera en la lectura y escritura de bloques
void* escribir_bloque(void* args) {
 
    t_list* valores = (t_list*) args;
    int bloque = *(int*)list_get(valores, 0);

    /*
    void* buffer = malloc(SIZE_BLOCK);

    

    pthread_mutex_lock(&locks[bloque]);

    FILE* swap_file = fopen(PATH_SWAP, "rb+");
    fseek(swap_file, bloque * SIZE_BLOCK, SEEK_SET);
    fwrite(buffer, SIZE_BLOCK, 1, swap_file);
    fclose(swap_file);

    pthread_mutex_unlock(&locks[bloque]);  */


    log_info(logger, "## Escritura del bloque: <%d>", bloque);

    enviar_cod_op(SOCKET_CONEXION_MEMORIA, OP_SW_KM_ESCRITURA_BLOQUE_ACK);

    list_destroy_and_destroy_elements(valores, free); // liberar la lista y sus elementos
    
    return NULL;
}