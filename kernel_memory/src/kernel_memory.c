#include "kernel_memory.h"
#include "kernel_conexiones.h"

//Variables Globales
int segment_max_size;
e_algoritmo_asignacion algoritmo_asignacion; //Algoritmo de asignación de memoria, por defecto BEST_FIT, se actualizará con el valor del config.
t_swap* swap;                     // Informacion del modulo swap conectado, (socket, tamanio total y del bloque)
t_list* tabla_segmentos_swap;       // Tabla de segmentos suspendidos
bool* bloques_swap_ocupados;
int cantidad_bloques_swap;
t_physical_memory* physical_memory; //representa la memoria física total del sistema, incluyendo los memory sticks conectados, con su cantidad total de memoria y la lista de memorias conectadas.
char* scripts_basepath;
t_dictionary* diccionario_procesos; // Diccionario para almacenar los "PCB" de los procesos en memoria, con el PID como clave.
t_dictionary* diccionario_programas; // Diccionario para almacenar las instrucciones de cada proceso, con el PID como clave.
t_list* lista_memorias;
int instruction_delay;
int compaction_delay;

sem_t sem_operacion_stick;
bool estado_operacion_stick;

void* datos_operacion_stick;
int tamanio_datos_operacion_stick;

pthread_mutex_t mutex_operacion_stick;
pthread_mutex_t mutex_solicitud_stick;

int main(int argc, char* argv[]) {

    if(argc < 2){
        printf("Uso: %s <config>\n", argv[0]);
        return EXIT_FAILURE;
    }

    t_log* logger = log_create("kernel_memory.log", "KERNEL_MEMORY", 1, LOG_LEVEL_INFO); //Revisar si se hace global o no el logger.

    t_config* config = config_create(argv[1]);
    char* puerto = config_get_string_value(config, "PUERTO_ESCUCHA");
    scripts_basepath = config_get_string_value(config, "SCRIPTS_BASEPATH"); 
    char* algoritmo_asignacion_str = config_get_string_value(config, "ALLOCATION_STRATEGY");
    algoritmo_asignacion = get_algoritmo_asignacion_from_string(algoritmo_asignacion_str);
    segment_max_size = config_get_int_value(config, "SEGMENT_MAX_SIZE");
    instruction_delay = config_get_int_value(config, "INSTRUCTION_DELAY");
    compaction_delay = config_get_int_value(config, "COMPACTION_DELAY");


    diccionario_procesos = dictionary_create();
    diccionario_programas = dictionary_create();
    physical_memory = t_physical_memory_new();
    lista_cpus_conectadas = list_create();   // NUEVO
    solicitudes_pendientes_memoria = list_create(); 

    swap = NULL;
    tabla_segmentos_swap = list_create();
    bloques_swap_ocupados = NULL;
    cantidad_bloques_swap = 0;
    
    sem_init(&sem_operacion_stick, 0, 0);
    estado_operacion_stick=false;

    datos_operacion_stick = NULL;
    tamanio_datos_operacion_stick = 0;

    pthread_mutex_init(&mutex_operacion_stick, NULL);
    pthread_mutex_init(&mutex_solicitud_stick, NULL);
    pthread_mutex_init(&mutex_solicitudes_pendientes, NULL);
    

    log_info(logger, "Iniciando Kernel Memory");
    int servidor = iniciar_servidor(logger, "KERNEL_MEMORY", NULL, puerto);

    if(servidor == -1){
        log_error(logger, "Error iniciando servidor kernel_memory");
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
