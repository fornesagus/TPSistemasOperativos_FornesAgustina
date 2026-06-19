#include "kernel_memory.h"
#include "kernel_conexiones.h"

//Variables Globales
int g_segment_max_size;
e_algoritmo_asignacion g_algoritmo_asignacion; //Algoritmo de asignación de memoria, por defecto BEST_FIT, se actualizará con el valor del config.
t_swap* g_swap; 
t_physical_memory* g_physical_memory; //representa la memoria física total del sistema, incluyendo los memory sticks conectados, con su cantidad total de memoria y la lista de memorias conectadas.
char* g_scripts_basepath;
t_dictionary* g_diccionario_procesos; // Diccionario para almacenar los "PCB" de los procesos en memoria, con el PID como clave.
t_dictionary* g_diccionario_programas; // Diccionario para almacenar las instrucciones de cada proceso, con el PID como clave.

int g_instruction_delay;
int g_compaction_delay;

int main(int argc, char* argv[]) {

    if(argc < 2){
        printf("Uso: %s <config>\n", argv[0]);
        return EXIT_FAILURE;
    }

    t_log* logger = log_create("kernel_memory.log", "KERNEL_MEMORY", 1, LOG_LEVEL_INFO); //Revisar si se hace global o no el logger.

    t_config* config = config_create(argv[1]);
    char* puerto = config_get_string_value(config, "PUERTO_ESCUCHA");
    g_scripts_basepath = config_get_string_value(config, "SCRIPTS_BASEPATH"); 
    char* algoritmo_asignacion_str = config_get_string_value(config, "ALLOCATION_STRATEGY");
    g_algoritmo_asignacion = get_algoritmo_asignacion_from_string(algoritmo_asignacion_str);
    g_segment_max_size = config_get_int_value(config, "SEGMENT_MAX_SIZE"); //Pq las variables se llaman así
    g_instruction_delay = config_get_int_value(config, "INSTRUCTION_DELAY");
    g_compaction_delay = config_get_int_value(config, "COMPACTION_DELAY");


    g_diccionario_procesos = dictionary_create();
    g_diccionario_programas = dictionary_create();
    g_physical_memory = t_physical_memory_new();
    
    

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

