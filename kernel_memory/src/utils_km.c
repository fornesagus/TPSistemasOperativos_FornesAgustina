#include "utils_km.h"

// INICIALIZADORES, CONSTRUCTORES y DESTROY
// *_create: crea e inicializa la estructura a partir de parámetros.
// *_new: crea e inicializa la estructura con valores por defecto.

t_pcb_memoria* t_pcb_memoria_new() {
    t_pcb_memoria* pcb = malloc(sizeof(t_pcb_memoria));
    pcb->path_instrucciones = NULL; // Inicializamos con una cadena vacía, se asignará el valor real cuando se reciba el paquete del Kernel Scheduler.
    pcb->contexto_exec = t_exec_context_new();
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

t_exec_context* t_exec_context_new() {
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

t_programa* t_programa_new() {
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

t_memory_stick* t_memory_stick_create(int socket_conexion,int size_memoria,int base_fisica) {
    t_memory_stick* new_memory_stick = malloc(sizeof(t_memory_stick));
    new_memory_stick->id = g_siguiente_id_stick_memory;
    g_siguiente_id_stick_memory++;
    new_memory_stick->socket_conexion = socket_conexion;
    new_memory_stick->size_memoria = size_memoria;
    new_memory_stick->base_fisica = base_fisica;
    return new_memory_stick;
}

t_swap* t_swap_create (int socket_conexion, int size_total, int size_block) {
    t_swap* new_swap = malloc(sizeof(t_swap));
    new_swap->socket_conexion = socket_conexion;
    new_swap->size_total = size_total;
    new_swap->size_block = size_block;
    return new_swap;
}

t_physical_memory* t_physical_memory_new() {
    t_physical_memory* physical_memory = malloc(sizeof(t_physical_memory));

    physical_memory->cant_memory_sticks = 0;
    physical_memory->lista_sticks = list_create();

    //Necesita saber los segmentos que ya exiten y para poder ocupar los vacios, por lo que le envia la tabla
    physical_memory->cant_segmentos = 0;
    physical_memory->segmentos = list_create();

    physical_memory->total_physical_memory = 0;

    return physical_memory;
}

void t_physical_memory_destroy(t_physical_memory* physical_memory) {
    if (physical_memory == NULL) return;
    list_destroy_and_destroy_elements(physical_memory->lista_sticks, free);
    list_destroy_and_destroy_elements(physical_memory->segmentos, free);
    free(physical_memory);
} 


//MEMORY_STICKS
int add_memory_stick(t_memory_stick* new_memory_stick) {
    //seccion critica.
    list_add(g_physical_memory->lista_sticks, new_memory_stick);
    g_physical_memory->cant_memory_sticks++;
    g_physical_memory->total_physical_memory += new_memory_stick->size_memoria;
    return 1;
}




t_memory_stick* get_memory_stick_por_direccion(int dir_fisica) {

    for(int i = 0; i < g_physical_memory->cant_memory_sticks; i++) {

        t_memory_stick* stick = list_get(g_physical_memory->lista_sticks, i);

        int inicio = stick->base_fisica;
        int fin = stick->base_fisica + stick->size_memoria;

        if(dir_fisica >= inicio && dir_fisica < fin) {
            return stick;
        }
    }

    return NULL;
}

//SEGMENTOS

t_rta_creacion_segmento crear_segmento_a_proceso(int id_segmento, int size_segmento, int id_proceso) {
    char* id_proceso_str = string_itoa(id_proceso);

    t_pcb_memoria* pcb = (t_pcb_memoria*) dictionary_get(g_diccionario_procesos, id_proceso_str);

    if (pcb == NULL) {
        free(id_proceso_str);
        return KM_SEGMENTO_PROCESO_NO_EXISTE;
    }

    if (size_segmento <= 0 || size_segmento > g_segment_max_size) {
        free(id_proceso_str);
        return KM_SEGMENTO_TAMANIO_INVALIDO;
    }

    int base_fisica_hueco = buscar_hueco_libre(size_segmento);

    if (base_fisica_hueco == -1) {
        free(id_proceso_str);

        if (hay_memoria_total_para(size_segmento)) {
            return KM_SEGMENTO_REQUIERE_COMPACTACION;
        }

        return KM_SEGMENTO_SIN_MEMORIA;
    }

    t_segmento* segmento = t_segmento_create(
        id_segmento,
        id_proceso,
        size_segmento,
        base_fisica_hueco
    );

    add_segmento_a_proceso(segmento, id_proceso);
    add_segmento_a_physical_memory(segmento);

    free(id_proceso_str);

    return KM_SEGMENTO_OK;
}

int add_segmento_a_proceso (t_segmento* segmento, int id_proceso) {
    char* id_proceso_str = string_itoa(id_proceso);//liberar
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
    //Se agrega en orden ya que es necesario para los algoritmos de busqueda de hueco libre.
    list_add_sorted(g_physical_memory->segmentos, segmento, segmento_menor_base);
    g_physical_memory->cant_segmentos++; //necesario para los algoritmos
    return 1;
    
}

t_segmento* find_segmento_de_proceso(int pid, int id_segmento) {

    char* pid_str = string_itoa(pid);

    t_pcb_memoria* pcb = (t_pcb_memoria*)dictionary_get(g_diccionario_procesos, pid_str);

    free(pid_str);

    if (pcb == NULL)
        return NULL;

    bool _match_segmento(void* elem) {
        t_segmento* seg = elem;
        return seg->id_segmento == id_segmento;
    }

    return list_find(pcb->segmentos, _match_segmento);
}

t_rta_eliminacion_segmento eliminar_segmento_de_proceso(int id_segmento, int id_proceso){
    char* id_proceso_str = string_itoa(id_proceso);

    t_pcb_memoria* pcb = (t_pcb_memoria*) dictionary_get(g_diccionario_procesos, id_proceso_str);

    free(id_proceso_str);

    if(pcb == NULL){
        return KM_DELETE_SEGMENTO_PROCESO_NO_EXISTE;
    }

    t_segmento* segmento = NULL;

    for(int i= 0; i < list_size(pcb->segmentos); i++){
        t_segmento* seg = list_get(pcb->segmentos, i);

        if(seg->id_segmento == id_segmento) {
            segmento = list_remove(pcb->segmentos, i);
            break;
        }
    }

    if(segmento == NULL){
        return KM_DELETE_SEGMENTO_NO_EXISTE;
    }

    for(int i = 0; i < list_size(g_physical_memory->segmentos); i++){
        t_segmento* seg = list_get(g_physical_memory->segmentos, i);

        if(seg == segmento){
            list_remove(g_physical_memory->segmentos, i);
            break;
        }
    }

    if(g_physical_memory->cant_segmentos > 0){
        g_physical_memory->cant_segmentos--;
    }

    free(segmento);

    return KM_DELETE_SEGMENTO_OK;
}

t_rta_finalizacion_proceso finalizar_proceso(int pid) {
    char* pid_str = string_itoa(pid);

    t_pcb_memoria* pcb = dictionary_get(g_diccionario_procesos, pid_str);

    if(pcb == NULL){
        free(pid_str); 
        return KM_FINALIZAR_PROCESO_NO_EXISTE;
    }

    while(list_size(pcb->segmentos) > 0) {
        t_segmento* segmento = list_get(pcb->segmentos, 0);

        eliminar_segmento_de_proceso(segmento->id_segmento, pid);
    }

    dictionary_remove(g_diccionario_procesos, pid_str);

    t_programa* programa = (t_programa*) dictionary_remove(g_diccionario_programas, pid_str);

    if(programa != NULL){
        t_programa_destroy(programa);
    }

    free(pid_str);

    free(pcb->path_instrucciones);
    free(pcb->contexto_exec);
    list_destroy(pcb->segmentos);
    free(pcb);

    return KM_FINALIZAR_PROCESO_OK;
}

bool segmento_menor_base(void* a, void* b) {
    t_segmento* seg_a =(t_segmento*) a;
    t_segmento* seg_b = (t_segmento*) b;

    return seg_a->base_fisica <= seg_b->base_fisica;
}

//ASIGNACION DE MEMORIA

int memoria_ocupada_total() {
    int total = 0;

    if (g_physical_memory == NULL || g_physical_memory->segmentos == NULL) {
        return 0;
    }

    for (int i = 0; i < g_physical_memory->cant_segmentos; i++) {
        t_segmento* seg = list_get(g_physical_memory->segmentos, i);

        if (seg != NULL) {
            total += seg->size;
        }
    }

    return total;
}

int memoria_libre_total() {
    if (g_physical_memory == NULL) {
        return 0;
    }

    return g_physical_memory->total_physical_memory - memoria_ocupada_total();
}

bool hay_memoria_total_para(int size_segmento) {
    return memoria_libre_total() >= size_segmento;
}


//Debe contemplar 3 casos, si el segmento libre es continuo; si no le pide a KS compactacion; si no hay espacio en Memo rechaza
//Retorna la dirección física global del hueco encontrado, o -1 si no se encontró un hueco adecuado.
int buscar_hueco_libre(int size_segmento) {
    switch(g_algoritmo_asignacion) {
        case BEST_FIT:{
           return algoritmo_best_fit(size_segmento); 
           break;
        }
            
        case WORST_FIT:{
            return algoritmo_worst_fit(size_segmento);
            break;
        }
        default:
            return -1;
    }
}

int get_algoritmo_asignacion_from_string(const char* algoritmo_str) {
    if (strcmp(algoritmo_str, "BEST") == 0) {
        return BEST_FIT;
    } else if (strcmp(algoritmo_str, "WORST") == 0) {
        return WORST_FIT;
    } else {
        // Valor por defecto o manejo de error
        return -1;
    }
}

int algoritmo_best_fit(int size_segmento) {
    int mejor_base = -1;
    int mejor_hueco = -1;

    int inicio_libre = 0;

    for(int i = 0; i < g_physical_memory->cant_segmentos; i++) {

        t_segmento* seg = list_get(g_physical_memory->segmentos, i);

        int hueco_size = seg->base_fisica - inicio_libre;

        if(hueco_size >= size_segmento &&
           (mejor_hueco == -1 || hueco_size < mejor_hueco)) {

            mejor_hueco = hueco_size;
            mejor_base = inicio_libre;
        }

        inicio_libre = seg->base_fisica + seg->size;
    }

    int hueco_final = g_physical_memory->total_physical_memory - inicio_libre;

    if(hueco_final >= size_segmento &&
       (mejor_hueco == -1 || hueco_final < mejor_hueco)) {

        mejor_hueco = hueco_final;
        mejor_base = inicio_libre;
    }

    return mejor_base;
}
int algoritmo_worst_fit(int size_segmento) {
    int peor_base = -1;
    int peor_hueco = -1;

    int inicio_libre = 0;

    for(int i = 0; i < g_physical_memory->cant_segmentos; i++) {

        t_segmento* seg = list_get(g_physical_memory->segmentos, i);

        int hueco_size = seg->base_fisica - inicio_libre;

        if(hueco_size >= size_segmento &&
           (peor_hueco == -1 || hueco_size > peor_hueco)) {

            peor_hueco = hueco_size;
            peor_base = inicio_libre;
        }

        inicio_libre = seg->base_fisica + seg->size;
    }

    int hueco_final = g_physical_memory->total_physical_memory - inicio_libre;

    if(hueco_final >= size_segmento &&
       (peor_hueco == -1 || hueco_final > peor_hueco)) {

        peor_hueco = hueco_final;
        peor_base = inicio_libre;
    }

    return peor_base;
}




//INSTRUCCIONES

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


//LECTURA y ESCRITURA MEMORIA
//offset_stick nos puede llegar a servir para saber cuánto espacio queda dentro del stick

int write_in_memory_stick(t_memory_stick* stick, int dir_fisica, void* buffer_datos, int size)
{
    t_paquete* paquete = crear_paquete(OP_KM_MS_WRITE, crear_buffer());
    agregar_a_paquete(paquete, &dir_fisica, sizeof(int));
    agregar_a_paquete(paquete, &size, sizeof(int));
    agregar_a_paquete(paquete, buffer_datos, size);

    enviar_paquete(paquete, stick->socket_conexion);
    destruir_paquete(paquete);

    int cod_respuesta = recibir_cod_op(stick->socket_conexion);

    if (cod_respuesta == OP_MS_KM_WRITE_ACK) return 0;

    return -1;
}

t_acceso_memory_resultado write_in_memory(int pid, int dir_logica, int size, void* buffer_datos, t_log* logger){ //preguntar,
    int bytes_restantes = size;
    int offset_buffer = 0;
    int dir_fisica_actual;

    int id_segmento= floor(dir_logica / g_segment_max_size);
    int offset = dir_logica % g_segment_max_size;

    t_segmento* segmento = find_segmento_de_proceso(pid, id_segmento);

    if (segmento == NULL) return MEMORY_ACCESS_SEG_FAULT; //TODO:Checkear si no es solo ERROR y no SEG_FAULT

    if (offset + size > segmento->size) return MEMORY_ACCESS_SEG_FAULT;


    dir_fisica_actual = segmento->base_fisica + offset; 

    while(bytes_restantes > 0) {
        int bytes_a_escribir;
        t_memory_stick* stick = get_memory_stick_por_direccion(dir_fisica_actual);

        if(stick == NULL)
            return -1;

        int offset_stick = dir_fisica_actual - stick->base_fisica; //representa el desplazamiento dentro del stick.

        int espacio_disponible = stick->size_memoria - offset_stick;

        if(bytes_restantes < espacio_disponible){
            bytes_a_escribir = bytes_restantes;
        }   
        else{
            bytes_a_escribir = espacio_disponible;
        }

        // enviar escritura al stick
        int resultado = write_in_memory_stick(
            stick,
            dir_fisica_actual,
            (char*)buffer_datos + offset_buffer,
            bytes_a_escribir
        );

        if (resultado != 0) {
            return MEMORY_ACCESS_ERROR;
        }

        log_info(logger, "## PID: %d - Escritura - Dir. Física: %d - Tamaño: %d",
            pid,
            dir_fisica_actual,
            bytes_a_escribir
        );

        dir_fisica_actual += bytes_a_escribir;
        offset_buffer += bytes_a_escribir;
        bytes_restantes -= bytes_a_escribir;
    }
    return 0;
}


//LECTURA DE MEMORY
int read_in_memory_stick(t_memory_stick* stick, int dir_fisica, void* buffer_salida, int size)
{
    t_paquete* paquete = crear_paquete(OP_KM_MS_READ, crear_buffer());
    agregar_a_paquete(paquete, &dir_fisica, sizeof(int));
    agregar_a_paquete(paquete, &size, sizeof(int));
    enviar_paquete(paquete, stick->socket_conexion);
    destruir_paquete(paquete);

    int cod_respuesta = recibir_cod_op(stick->socket_conexion);

    if (cod_respuesta != OP_MS_KM_READ_RESP)
        return -1;

    t_list* datos = recibir_paquete(stick->socket_conexion);
    void* datos_leidos = list_get(datos, 0);
    memcpy(buffer_salida, datos_leidos, size);
    list_destroy_and_destroy_elements(datos, free);

    return 0;
}

t_acceso_memory_resultado read_in_memory(int pid, int dir_logica, int size, void* buffer_datos, t_log* logger)
{
    int bytes_restantes = size;
    int offset_buffer = 0;

    int id_segmento = floor(dir_logica / g_segment_max_size);
    int offset = dir_logica % g_segment_max_size;

    t_segmento* segmento = find_segmento_de_proceso(pid, id_segmento);

    if (segmento == NULL) {
        return MEMORY_ACCESS_SEG_FAULT;//TODO
    }

    if (offset + size > segmento->size) {
        return MEMORY_ACCESS_SEG_FAULT;
    }
    int dir_fisica_actual = segmento->base_fisica + offset;

    while (bytes_restantes > 0) {
        t_memory_stick* stick = get_memory_stick_por_direccion(dir_fisica_actual);

        if (stick == NULL)
            return -1;

        int offset_stick = dir_fisica_actual - stick->base_fisica;
        int espacio_disponible = stick->size_memoria - offset_stick;

        int bytes_a_leer = (bytes_restantes < espacio_disponible)
                           ? bytes_restantes
                           : espacio_disponible;

        int resultado = read_in_memory_stick(
            stick,
            offset_stick,
            (char*) buffer_datos + offset_buffer,
            bytes_a_leer
        );

        if (resultado != 0) {
            return MEMORY_ACCESS_ERROR;
        }

        log_info (logger, "## PID: %d - Lectura - Dir. Física: %d - Tamaño: %d",
            pid,
            dir_fisica_actual,
            bytes_a_leer
        );

        dir_fisica_actual += bytes_a_leer;
        offset_buffer     += bytes_a_leer;
        bytes_restantes   -= bytes_a_leer;
    }

    return 0;
}






