#include "kernel_memory.h"
#include "kernel_conexiones.h"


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
    // Aquí iría la lógica para leer el archivo de instrucciones a partir del path recibido, y agregar la lista de instrucciones al diccionario de instrucciones, con el PID como clave.
    t_programa* programa = malloc(sizeof(t_programa));
    programa->instrucciones = list_create();
    programa->cantidad = 0;

    // CREADO POR IA, REVISAR---------------------------
    FILE* archivo = fopen(path_instrucciones, "r");
    if (archivo == NULL) {
        log_error(logger, "No se pudo abrir el archivo de instrucciones: %s", path_instrucciones);
        dictionary_put(diccionario_programas, string_itoa(pid), programa);
        return;
    }

    char buffer[256];
    while (fgets(buffer, sizeof(buffer), archivo) != NULL) {
        size_t len = strlen(buffer);
        if (len > 0 && buffer[len - 1] == '\n') {
            buffer[len - 1] = '\0';
        }
        char* instruccion = strdup(buffer);
        if (instruccion == NULL) {
            log_error(logger, "No se pudo asignar memoria para una instrucción del proceso %d", pid);
            fclose(archivo);
            dictionary_put(diccionario_programas, string_itoa(pid), programa);
            return;
        }
        list_add(programa->instrucciones, instruccion);
        programa->cantidad++;
    }
    // FIN CREADO POR IA, REVISAR-------------------------
    fclose(archivo);
    dictionary_put(diccionario_programas, string_itoa(pid), programa); //preguntar
    log_info(logger, "Se agregaron %d instrucciones del proceso %d al diccionario", programa->cantidad, pid);
}





void enviar_contexto_a_cpu(int socket_cliente, t_log* logger, t_registros_cpu* registros) {
    t_paquete* paquete = crear_paquete(3, crear_buffer());
    agregar_a_paquete(paquete, registros, sizeof(t_registros_cpu));
    enviar_paquete(paquete, socket_cliente);
    destruir_paquete(paquete);
}

t_registros_cpu* obtener_contexto_ejecucion(int pid, t_log* logger) {
    t_pcb_memoria* pcb = dictionary_get(diccionario_procesos, string_itoa(pid));

    if (pcb == NULL) {
        log_error(logger, "No se encontró el contexto para PID: %d", pid);
        return NULL;
    }
    log_info(logger, "Contexto de ejecución obtenido para PID: %d", pid);
    return &(pcb->registros);
}


void actualizar_contexto_ejecucion(int pid, t_registros_cpu* registros_actualizados, t_log* logger) {
    t_pcb_memoria* pcb = dictionary_get(diccionario_procesos, string_itoa(pid));

    if (pcb == NULL) {
        log_error(logger, "No se encontró el PCB para PID: %d", pid);
        return;
    }

    pcb->registros = *registros_actualizados;

    log_info(logger, "Contexto actualizado para PID: %d", pid);
}



void* serializar_t_registros_cpu (t_registros_cpu* registros) {
    void* stream = malloc(7*sizeof(uint32_t)+4*sizeof(uint8_t)); //tamaño total del stream de registros
    memcpy(stream, &registros->PC, sizeof(uint32_t));
    memcpy(stream + sizeof(uint32_t), &registros->AX, sizeof(uint8_t));
    memcpy(stream + sizeof(uint32_t) + sizeof(uint8_t), &registros->BX, sizeof(uint8_t));
    memcpy(stream + sizeof(uint32_t) + 2*sizeof(uint8_t), &registros->CX, sizeof(uint8_t));
    memcpy(stream + sizeof(uint32_t) + 3*sizeof(uint8_t), &registros->DX, sizeof(uint8_t));
    memcpy(stream + sizeof(uint32_t) + 4*sizeof(uint8_t), &registros->EAX, sizeof(uint32_t));
    memcpy(stream + sizeof(uint32_t)*2 + 4*sizeof(uint8_t), &registros->EBX, sizeof(uint32_t));
    memcpy(stream + sizeof(uint32_t)*3 + 4*sizeof(uint8_t), &registros->ECX, sizeof(uint32_t));
    memcpy(stream + sizeof(uint32_t)*4 + 4*sizeof(uint8_t), &registros->EDX, sizeof(uint32_t));
    memcpy(stream + sizeof(uint32_t)*5 + 4*sizeof(uint8_t), &registros->SI, sizeof(uint32_t));
    memcpy(stream + sizeof(uint32_t)*6 + 4*sizeof(uint8_t), &registros->DI, sizeof(uint32_t));

    return stream;
}

t_registros_cpu* deserializar_t_registros_cpu (void* stream) {
    t_registros_cpu* registros = malloc(sizeof(t_registros_cpu));
    memcpy(&registros->PC, stream, sizeof(uint32_t));
    memcpy(&registros->AX, stream + sizeof(uint32_t), sizeof(uint8_t));
    memcpy(&registros->BX, stream + sizeof(uint32_t) + sizeof(uint8_t), sizeof(uint8_t));
    memcpy(&registros->CX, stream + sizeof(uint32_t) + 2*sizeof(uint8_t), sizeof(uint8_t));
    memcpy(&registros->DX, stream + sizeof(uint32_t) + 3*sizeof(uint8_t), sizeof(uint8_t));
    memcpy(&registros->EAX, stream + sizeof(uint32_t) + 4*sizeof(uint8_t), sizeof(uint32_t));
    memcpy(&registros->EBX, stream + sizeof(uint32_t)*2 + 4*sizeof(uint8_t), sizeof(uint32_t));
    memcpy(&registros->ECX, stream + sizeof(uint32_t)*3 + 4*sizeof(uint8_t), sizeof(uint32_t));
    memcpy(&registros->EDX, stream + sizeof(uint32_t)*4 + 4*sizeof(uint8_t), sizeof(uint32_t));
    memcpy(&registros->SI, stream + sizeof(uint32_t)*5 + 4*sizeof(uint8_t), sizeof(uint32_t));
    memcpy(&registros->DI, stream + sizeof(uint32_t)*6 + 4*sizeof(uint8_t), sizeof(uint32_t));

    return registros;

}
