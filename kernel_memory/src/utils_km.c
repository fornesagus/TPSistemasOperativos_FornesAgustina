#include "utils_km.h"

char* obtener_instruccion(int pid, int pc, t_log* logger) {
    // Aquí iría la lógica para obtener la instrucción correspondiente al PC recibido del CPU.
    t_programa* programa = dictionary_get(g_diccionario_programas, string_itoa(pid));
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


int cargar_instrucciones_a_programa(t_programa* programa, char* path_instrucciones, t_log* logger) {

    char path_completo[512];

    snprintf(
        path_completo,
        sizeof(path_completo),
        "%s/%s",
        g_scripts_basepath,
        path_instrucciones
    );

    FILE* archivo = fopen(path_completo, "r");

    if (archivo == NULL) {

        log_error(
            logger,
            "No se pudo abrir el archivo de instrucciones: %s",
            path_completo
        );

        return -1;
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
            free(linea);
            fclose(archivo);
            return -2;
        }

        list_add(programa->instrucciones, instruccion);

        programa->cantidad++;
    }

    free(linea);

    fclose(archivo);

    return 1;
}

t_exec_context* obtener_contexto_ejecucion(int pid, t_log* logger) {
    char* pid_str = string_itoa(pid);
    t_pcb_memoria* pcb = (t_pcb_memoria*)dictionary_get(g_diccionario_procesos, pid_str);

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
    t_pcb_memoria* pcb = (t_pcb_memoria*)dictionary_get(g_diccionario_procesos, pid_str);

    if (pcb == NULL) {
        log_error(logger, "No se encontró el PCB para PID: %d", pid);
        return;
    }
    *(pcb->contexto_exec) = *(registros_actualizados);

    log_info(logger, "Contexto actualizado para PID: %d", pid);
    free(pid_str);
}


int add_memory_stick(t_memory_stick* new_memory_stick) {
    //seccion critica.
    list_add(g_physical_memory->lista_sticks, new_memory_stick);
    g_physical_memory->cant_memory_sticks++;
    g_physical_memory->total_physical_memory += new_memory_stick->size_memoria;
    return 1;
}

t_segmento* crear_segmento_de_proceso (int id_segmento, int size_segmento, int id_proceso) {
    char* id_proceso_str = string_itoa(id_proceso);
    t_pcb_memoria* pcb = (t_pcb_memoria*)dictionary_get(g_diccionario_procesos, id_proceso_str);
    if (pcb == NULL) {
        free(id_proceso_str);
        return NULL; // No se encontró el proceso
    }
    int base_fisica_hueco = buscar_hueco_libre(size_segmento);
    if (base_fisica_hueco == -1) {
        free(id_proceso_str);
        return NULL; // No se encontró un hueco libre adecuado    
    }
    t_segmento* segmento = t_segmento_create(id_segmento, id_proceso, size_segmento, base_fisica_hueco);
    free(id_proceso_str);
    return segmento; // Segmento agregado exitosamente
}

int add_segmento_a_proceso (t_segmento* segmento, int id_proceso) {
    char* id_proceso_str = string_itoa(id_proceso);
    t_pcb_memoria* pcb = (t_pcb_memoria*)dictionary_get(g_diccionario_procesos, id_proceso_str);
    if (pcb == NULL) {
        free(id_proceso_str);
        return -1; // No se encontró el proceso
    }
    list_add(pcb->segmentos,segmento);
    free(id_proceso_str);
    return 1; // Segmento agregado al proceso exitosamente
}

int add_segmento_a_physical_memory(t_segmento* segmento) {
    list_add_sorted(g_physical_memory->segmentos, segmento, segmento_menor_base);
    return 1;
    
}

int buscar_hueco_libre(int size_segmento) {
    // Aquí iría la lógica para buscar un hueco libre en la memoria física que pueda alojar un segmento del tamaño solicitado.
    // Por ahora, esta función es un stub y siempre devuelve -1, indicando que no se encontró un hueco libre.
    return -1;
}

int algoritmo_best_fit(int size_segmento) {

    // Aquí iría la lógica para implementar el algoritmo de asignación de memoria Best Fit, buscando el hueco más pequeño que pueda alojar el segmento solicitado.
    // Por ahora, esta función es un stub y siempre devuelve -1, indicando que no se encontró un hueco adecuado.
    return -1;
}
int algoritmo_worst_fit(int size_segmento) {
    // Aquí iría la lógica para implementar el algoritmo de asignación de memoria Worst Fit, buscando el hueco más grande disponible para alojar el segmento solicitado.
    // Por ahora, esta función es un stub y siempre devuelve -1, indicando que no se encontró un hueco adecuado.
    return -1;
}

int segmento_menor_base(void* a, void* b) {
    t_segmento* seg_a = a;
    t_segmento* seg_b = b;

    return seg_a->base_fisica <= seg_b->base_fisica;
}

//Funciones para crear nuevas estructuras (PCBs, programas, memoria, swap) y agregar memorias a la lista de memorias conectadas.
//*_create es para cuando se crea la estructura en base a parametros.
//*_new es para cuando se crea uno por defecto. 

t_pcb_memoria* t_pcb_memoria_create() {
    t_pcb_memoria* pcb = malloc(sizeof(t_pcb_memoria));
    pcb->path_instrucciones = NULL; // Inicializamos con una cadena vacía, se asignará el valor real cuando se reciba el paquete del Kernel Scheduler.
    pcb->contexto_exec = t_exec_context_create();
    pcb->segmentos = list_create();
    return pcb;
}

void t_pcb_memoria_destroy(t_pcb_memoria* pcb) {
    if (pcb == NULL) return;
    free(pcb->path_instrucciones);
    free(pcb->contexto_exec);
    list_destroy_and_destroy_elements(pcb->segmentos, free);
    free(pcb);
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

void t_programa_destroy(t_programa* programa) {
    list_destroy_and_destroy_elements(programa->instrucciones, free);
    free(programa);
}

t_segmento* t_segmento_create(int id_segmento,int id_proceso, int size, int base_fisica) {
    t_segmento* segmento = malloc(sizeof(t_segmento));
    segmento->id_segmento = id_segmento;
    segmento->id_proceso = id_proceso;
    segmento->base_fisica = base_fisica;
    segmento->size = size;
    return segmento;
}

t_memory_stick* t_memory_stick_new(int socket_conexion,int size_memoria,int base_fisica) {
    t_memory_stick* new_memory_stick = malloc(sizeof(t_memory_stick));
    new_memory_stick->id = g_siguiente_id_stick_memory;
    g_siguiente_id_stick_memory++;
    new_memory_stick->socket_conexion = socket_conexion;
    new_memory_stick->size_memoria = size_memoria;
    new_memory_stick->base_fisica = base_fisica;
    return new_memory_stick;
}

t_swap* t_swap_new(int socket_conexion, int size_total, int size_block) {
    t_swap* new_swap = malloc(sizeof(t_swap));
    new_swap->socket_conexion = socket_conexion;
    new_swap->size_total = size_total;
    new_swap->size_block = size_block;
    return new_swap;
}

t_physical_memory* t_physical_memory_create() {
    t_physical_memory* physical_memory = malloc(sizeof(t_physical_memory));
    physical_memory->cant_memory_sticks = 0;
    physical_memory->total_physical_memory = 0;
    physical_memory->lista_sticks = list_create();
    return physical_memory;
}

