#include "kernel_memory.h"
#include "kernel_conexiones.h"

const char* SCRIPTS_BASEPATH="/home/utnso/Desktop/tp-2026-1c-Los-Kernel-Panic/kernel_memory/programas/";

t_list* lista_memorias; // Lista para almacenar las memorias conectadas
t_dictionary* diccionario_procesos; // Diccionario para almacenar los "PCB" de los procesos en memoria, con el PID como clave.
t_dictionary* diccionario_programas; // Diccionario para almacenar las instrucciones de cada proceso, con el PID como clave.
t_dictionary* diccionario_instrucciones;

//variables globales 
char* PATH_BASE;
t_swap* swap;
int base_fisica_global = 0; // Variable global para asignar la dirección física global a cada memoria conectada, se va incrementando a medida que se conectan memorias nuevas.

int siguiente_id_stick_memory = 0; // Variable global para asignar IDs únicos a las memorias conectadas.

int main(int argc, char* argv[]) {

    if(argc < 2){
        printf("Uso: %s <config>\n", argv[0]);
        return EXIT_FAILURE;
    }

    t_log* logger = log_create("kernel_memory.log", "KERNEL_MEMORY", 1, LOG_LEVEL_INFO); //Revisar si se hace global o no el logger.

    t_config* config = config_create(argv[1]);

    char* puerto = config_get_string_value(config, "PUERTO_ESCUCHA");
    PATH_BASE = config_get_string_value(config, "PATH_BASE"); //revisar

    log_info(logger, "Iniciando Kernel Memory");

    int servidor = iniciar_servidor(logger, "KERNEL_MEMORY", NULL, puerto);

    if(servidor == -1){
        log_error(logger, "Error iniciando servidor kernel_memory");
        return EXIT_FAILURE;
    }

    log_info(logger, "Kernel Memory listo para recibir conexiones");

    lista_memorias = list_create();

    diccionario_procesos = dictionary_create();
    diccionario_programas = dictionary_create();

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

void agregar_memoria_a_lista(t_list* valores_paquete, t_log* logger, int socket_cliente) {
    int* cantidad_memoria= list_get(valores_paquete,0);
    t_memory_stick* memoria = malloc(sizeof(t_memory_stick));
    //seccion critica
    memoria->id = siguiente_id_stick_memory;
    siguiente_id_stick_memory++; 
    //seccion critica
    memoria->size_memoria = *cantidad_memoria;
    memoria->socket_conexion = socket_cliente;
    memoria->base_global = base_fisica_global;
    base_fisica_global += *cantidad_memoria; // Actualizamos la dirección física global para la próxima memoria que se conecte.

    list_add(lista_memorias, memoria); 
    log_info(logger, "Memoria agregada a la lista. Cantidad: %d", memoria->size_memoria);

    //avisamos al kernel_scheduler que se agregó una memoria nueva, para que pueda actualizar su información.
    t_paquete* paquete = crear_paquete(OP_KM_KS_NEW_STICK_MEMORY, crear_buffer()); //Código de operación para nuevo stick memory.
    agregar_a_paquete(paquete, cantidad_memoria, sizeof(int));
    enviar_paquete(paquete, socket_cliente_scheduler);
    destruir_paquete(paquete);
}

char* obtener_instruccion(int pid, int pc, t_log* logger) {
    // Aquí iría la lógica para obtener la instrucción correspondiente al PC recibido del CPU.
    t_programa* programa = dictionary_get(diccionario_programas, string_itoa(pid));
    if (programa == NULL) {
        log_error(logger, "No se encontró el programa con PID: %d", pid);
        return NULL;
    }
    if (pc < 0 || pc >= programa->cantidad) {
        log_error(logger, "PC fuera de rango para el proceso %d", pid);
        return NULL;
    }
    return (char*)list_get(programa->instrucciones, pc);
}

void enviar_intruccion_a_cpu(int socket_cliente, t_log* logger, char* instruccion) {
    t_paquete* paquete = crear_paquete(2, crear_buffer()); //Código de operación para enviar instrucción al CPU //Revisar
    agregar_a_paquete(paquete, instruccion, strlen(instruccion) + 1); // +1 para incluir el carácter nulo de fin de cadena
    enviar_paquete(paquete, socket_cliente);
    destruir_paquete(paquete);
}


void agregar_instrucciones_a_diccionario(int pid, char* path_instrucciones, t_log* logger) {

    t_programa* programa = t_programa_create();

    char path_completo[512];

    snprintf(
        path_completo,
        sizeof(path_completo),
        "%s/%s",
        SCRIPTS_BASEPATH,
        path_instrucciones
    );

    FILE* archivo = fopen(path_completo, "r");

    if (archivo == NULL) {

        log_error(
            logger,
            "No se pudo abrir el archivo de instrucciones: %s",
            path_completo
        );

        dictionary_put(
            diccionario_programas,
            string_itoa(pid),
            programa
        );

        return;
    }

    char* linea = NULL;
    size_t capacidad = 0;

    while (getline(&linea, &capacidad, archivo) != -1) {

        linea[strcspn(linea, "\n")] = '\0';

        if (strlen(linea) == 0) {
            continue;
        }

        char* instruccion = strdup(linea);

        if (instruccion == NULL) {

            log_error(
                logger,
                "No se pudo asignar memoria para una instrucción del proceso %d",
                pid
            );

            break;
        }

        list_add(programa->instrucciones, instruccion);

        programa->cantidad++;
    }

    free(linea);

    fclose(archivo);

    dictionary_put(
        diccionario_programas,
        string_itoa(pid),
        programa
    );

    log_info(
        logger,
        "Se agregaron %d instrucciones del proceso %d al diccionario",
        programa->cantidad,
        pid
    );
}

t_exec_context* obtener_contexto_ejecucion(int pid, t_log* logger) {
    char* pid_str = string_itoa(pid);
    t_pcb_memoria* pcb = (t_pcb_memoria*)dictionary_get(diccionario_procesos, pid_str);

    if (pcb == NULL) {
        log_error(logger, "No se encontró el contexto para PID: %d", pid);
        return NULL;
    }
    log_info(logger, "Contexto de ejecución obtenido para PID: %d", pid);
    free(pid_str);  
    return (pcb->contexto_exec);
}


void actualizar_contexto_ejecucion(int pid, t_exec_context* registros_actualizados, t_log* logger) {
    char* pid_str = string_itoa(pid);
    t_pcb_memoria* pcb = (t_pcb_memoria*)dictionary_get(diccionario_procesos, pid_str);

    if (pcb == NULL) {
        log_error(logger, "No se encontró el PCB para PID: %d", pid);
        return;
    }
    *(pcb->contexto_exec) = *(registros_actualizados);

    log_info(logger, "Contexto actualizado para PID: %d", pid);
    free(pid_str);
}




t_pcb_memoria* t_pcb_memoria_create() {
    t_pcb_memoria* pcb = malloc(sizeof(t_pcb_memoria));
    pcb->path_instrucciones = NULL; // Inicializamos con una cadena vacía, se asignará el valor real cuando se reciba el paquete del Kernel Scheduler.
    pcb->contexto_exec = t_exec_context_create();
    pcb->segmentos = list_create();
    return pcb;
}

t_exec_context* t_exec_context_create() {
    t_exec_context* contexto = malloc(sizeof(t_exec_context));
    contexto->PC = 0;
    contexto->AX = 0;
    contexto->BX = 0;
    contexto->CX = 0;
    contexto->DX = 0;
    contexto->EAX = 0;
    contexto->EBX = 0;
    contexto->ECX = 0;
    contexto->EDX = 0;
    contexto->SI = 0;
    contexto->DI = 0;
    return contexto;
}

t_programa* t_programa_create() {
    t_programa* programa = malloc(sizeof(t_programa));
    programa->instrucciones = list_create();
    programa->cantidad = 0;
    return programa;
}

