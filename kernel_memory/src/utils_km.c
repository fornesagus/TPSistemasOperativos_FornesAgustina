#include "utils_km.h"

// INICIALIZADORES, CONSTRUCTORES y DESTROY
// *_create: crea e inicializa la estructura a partir de parámetros.
// *_new: crea e inicializa la estructura con valores por defecto.{}

t_list* solicitudes_pendientes_memoria;
pthread_mutex_t mutex_solicitudes_pendientes;

t_pcb_memoria* t_pcb_memoria_new() {
    t_pcb_memoria* pcb = malloc(sizeof(t_pcb_memoria));
    pcb->path_instrucciones = NULL; // Inicializamos con una cadena vacía, se asignará el valor real cuando se reciba el paquete del Kernel Scheduler.
    pcb->contexto_exec = t_exec_context_new();
    pcb->segmentos = list_create();
    pcb->suspendido = false;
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

t_memory_stick* t_memory_stick_create(int socket_conexion, char* ip, char* puerto, int size_memoria, int base_fisica) {
    t_memory_stick* new_memory_stick = malloc(sizeof(t_memory_stick));

    new_memory_stick->id = siguiente_id_stick_memory;
    siguiente_id_stick_memory++;

    new_memory_stick->socket_conexion = socket_conexion;

    new_memory_stick->ip = strdup(ip);
    new_memory_stick->puerto = strdup(puerto);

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
    list_add(physical_memory->lista_sticks, new_memory_stick);
    physical_memory->cant_memory_sticks++;
    physical_memory->total_physical_memory += new_memory_stick->size_memoria;
    return 1;
}

t_memory_stick* get_memory_stick_por_direccion(int dir_fisica) {

    for(int i = 0; i < physical_memory->cant_memory_sticks; i++) {

        t_memory_stick* stick = list_get(physical_memory->lista_sticks, i);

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

    t_pcb_memoria* pcb = (t_pcb_memoria*) dictionary_get(diccionario_procesos, id_proceso_str);
    //Si el proceso existe
    if (pcb == NULL) {
        free(id_proceso_str);
        return KM_SEGMENTO_PROCESO_NO_EXISTE;
    }

    //Valida tamaño
    if (size_segmento <= 0 || size_segmento > segment_max_size) {
        free(id_proceso_str);
        return KM_SEGMENTO_TAMANIO_INVALIDO;
    }

    //valida que no sea un segmento duplicado
    if (find_segmento_de_proceso(id_proceso, id_segmento) != NULL) {
        free(id_proceso_str);
        return KM_SEGMENTO_YA_EXISTE;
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

void revisar_solicitudes_pendientes(t_log* logger) {
    pthread_mutex_lock(&mutex_solicitudes_pendientes);

    int i = 0;
    while (i < list_size(solicitudes_pendientes_memoria)) {
        t_solicitud_pendiente* sp = list_get(solicitudes_pendientes_memoria, i);

        if (proceso_esta_suspendido(sp->id_proceso)) {
            i++;
            continue;
        }

        t_rta_creacion_segmento resultado = crear_segmento_a_proceso(
            sp->id_segmento,
            sp->size_segmento,
            sp->id_proceso
        );

        if (resultado == KM_SEGMENTO_REQUIERE_COMPACTACION) {
            resultado = manejar_compactacion(
                sp->socket_scheduler,
                sp->id_proceso,
                sp->id_segmento,
                sp->size_segmento,
                logger
            );
        }

        if (resultado == KM_SEGMENTO_SIN_MEMORIA) {
            i++;
            continue;
        }

        // OK o error definitivo: en ambos casos la solicitud deja de estar pendiente
        log_resultado_creacion_segmento(resultado, sp->id_proceso, sp->id_segmento, sp->size_segmento, logger);
        responder_creacion_segmento(sp->socket_scheduler, sp->id_proceso, resultado);

        list_remove(solicitudes_pendientes_memoria, i);
        free(sp);
        // no incremento i: el próximo elemento ocupa esta posición
    }

    pthread_mutex_unlock(&mutex_solicitudes_pendientes);
}

int add_segmento_a_proceso (t_segmento* segmento, int id_proceso) {
    char* id_proceso_str = string_itoa(id_proceso);//liberar
    t_pcb_memoria* pcb = (t_pcb_memoria*)dictionary_get(diccionario_procesos, id_proceso_str);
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
    list_add_sorted(physical_memory->segmentos, segmento, segmento_menor_base);
    physical_memory->cant_segmentos++; //necesario para los algoritmos
    return 1;
    
}

bool matchea_segmento_id(t_segmento* segmento, int id_segmento) {

    if(segmento == NULL){
        return false;
    }

    if(segmento->id_segmento == id_segmento) {
        return true;
    }

    return false;
}

bool segmento_menor_base(void* a, void* b) {
    t_segmento* seg_a =(t_segmento*) a;
    t_segmento* seg_b = (t_segmento*) b;

    return seg_a->base_fisica <= seg_b->base_fisica;
}

t_segmento* find_segmento_de_proceso(int pid, int id_segmento) {

    char* pid_str = string_itoa(pid);

    t_pcb_memoria* pcb = (t_pcb_memoria*)dictionary_get(diccionario_procesos, pid_str);

    free(pid_str);

    if (pcb == NULL){
        return NULL;
    }

    for(int i = 0; i < list_size(pcb->segmentos); i++){

        t_segmento* segmento = list_get(pcb->segmentos, i);

        if(matchea_segmento_id(segmento, id_segmento)){
            return segmento;
        }
    }

    return NULL;
}

bool proceso_esta_suspendido(int pid) {
    char* pid_str = string_itoa(pid);
    t_pcb_memoria* pcb = dictionary_get(diccionario_procesos, pid_str);
    free(pid_str);
    return pcb != NULL && pcb->suspendido;
}

t_rta_eliminacion_segmento eliminar_segmento_de_proceso(int id_segmento, int id_proceso){
    char* id_proceso_str = string_itoa(id_proceso);

    t_pcb_memoria* pcb = (t_pcb_memoria*) dictionary_get(diccionario_procesos, id_proceso_str);

    free(id_proceso_str);

    if(pcb == NULL){
        return KM_DELETE_SEGMENTO_PROCESO_NO_EXISTE;
    }

    t_segmento* segmento = NULL;

    for(int i= 0; i < list_size(pcb->segmentos); i++){
        t_segmento* seg = list_get(pcb->segmentos, i);

        if(matchea_segmento_id(seg, id_segmento)){
            segmento = list_remove(pcb->segmentos, i);
            break;
        }
    }

    if(segmento == NULL){
        return KM_DELETE_SEGMENTO_NO_EXISTE;
    }

    for(int i = 0; i < list_size(physical_memory->segmentos); i++){
        t_segmento* seg = list_get(physical_memory->segmentos, i);

        if(seg == segmento){
            list_remove(physical_memory->segmentos, i);
            break;
        }
    }

    if(physical_memory->cant_segmentos > 0){
        physical_memory->cant_segmentos--;
    }

    free(segmento);

    return KM_DELETE_SEGMENTO_OK;
}

// PROCESOS

t_rta_finalizacion_proceso finalizar_proceso(int pid) {
    char* pid_str = string_itoa(pid);

    t_pcb_memoria* pcb = dictionary_get(diccionario_procesos, pid_str);

    if(pcb == NULL){
        free(pid_str); 
        return KM_FINALIZAR_PROCESO_NO_EXISTE;
    }

    liberar_segmentos_swap_de_proceso(pid);

    while(list_size(pcb->segmentos) > 0) {
        t_segmento* segmento = list_get(pcb->segmentos, 0);

        eliminar_segmento_de_proceso(segmento->id_segmento, pid);
    }

    dictionary_remove(diccionario_procesos, pid_str);

    t_programa* programa = (t_programa*) dictionary_remove(diccionario_programas, pid_str);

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

t_rta_suspension_proceso suspender_proceso(int pid, t_log* logger) {
    if(swap == NULL || bloques_swap_ocupados == NULL) {
        return KM_SUSPENDER_PROCESO_SWAP_NO_CONECTADO;
    }

    char* pid_str = string_itoa(pid);

    t_pcb_memoria* pcb = dictionary_get(diccionario_procesos, pid_str);

    free(pid_str);

    if(pcb == NULL) {
        return KM_SUSPENDER_PROCESO_NO_EXISTE;
    }

    pcb->suspendido = true;

    while(list_size(pcb->segmentos) > 0){
        t_segmento* segmento = list_get(pcb->segmentos, 0);
        
        int cantidad_bloques = cantidad_bloques_necesarios(segmento->size);
        t_list* bloques = reservar_bloques_swap(cantidad_bloques);

        if(bloques == NULL) {
            return KM_SUSPENDER_PROCESO_SIN_ESPACIO_SWAP;
        }

        int resultado_swap = copiar_segmento_a_swap(segmento, bloques, logger);

        if(resultado_swap != 0){
            liberar_bloques_swap(bloques);
            list_destroy(bloques);

            return KM_SUSPENDER_PROCESO_ERROR_SWAP;
        }

        t_segmento_en_swap* registro = malloc(sizeof(t_segmento_en_swap));

        registro->pid = pid;
        registro->id_segmento = segmento->id_segmento;
        registro->size_segmento = segmento->size;
        registro->cantidad_bloques = cantidad_bloques;
        registro->bloques_swap = bloques;
        

        list_add(tabla_segmentos_swap, registro);

        eliminar_segmento_de_proceso(segmento->id_segmento, pid);
    }

    revisar_solicitudes_pendientes(logger); 
    return KM_SUSPENDER_PROCESO_OK;
}

t_rta_desuspension_proceso desuspender_proceso(int pid, t_log* logger) {
    if(swap == NULL || bloques_swap_ocupados == NULL) {
        return KM_DESUSPENDER_PROCESO_SWAP_NO_CONECTADO;
    }

    char* pid_str = string_itoa(pid);
    t_pcb_memoria* pcb = dictionary_get(diccionario_procesos, pid_str);
    free(pid_str);

    if(pcb == NULL) { 
        return KM_DESUSPENDER_PROCESO_NO_EXISTE;
    }



    t_list* segmentos_swap = obtener_segmentos_swap_de_proceso(pid); 

    if(list_size(segmentos_swap) == 0) {
        list_destroy(segmentos_swap);
        return KM_DESUSPENDER_PROCESO_NO_ESTA_SUSPENDIDO;
    }

    int memoria_necesaria = 0;

    for(int i =0; i < list_size(segmentos_swap); i++) {
        t_segmento_en_swap* segmento_swap = list_get(segmentos_swap, i);
        memoria_necesaria += segmento_swap->size_segmento;
    }

    if(memoria_libre_total() < memoria_necesaria) {
        list_destroy(segmentos_swap);
        return KM_DESUSPENDER_PROCESO_SIN_MEMORIA;
    }

    t_list* reservas = list_create();

    for(int i = 0; i < list_size(segmentos_swap); i++) {
        t_segmento_en_swap* segmento_swap = list_get(segmentos_swap, i);

        int base_fisica = buscar_hueco_libre(segmento_swap->size_segmento);

        if(base_fisica == -1) {
            liberar_reservas_memoria_principal(reservas);
            list_destroy(segmentos_swap);
            return KM_DESUSPENDER_PROCESO_REQUIERE_COMPACTACION;
        }

        t_segmento* segmento_restaurado = t_segmento_create(
            segmento_swap->id_segmento,
            pid,
            segmento_swap->size_segmento,
            base_fisica
        );

        add_segmento_a_physical_memory(segmento_restaurado);
        list_add(reservas, segmento_restaurado);
    }

    for(int i = 0; i < list_size(segmentos_swap); i++) {
        t_segmento_en_swap* segmento_swap = list_get(segmentos_swap, i);
        t_segmento* segmento_restaurado = list_get(reservas, i);

        int resultado_restauracion = restaurar_segmento_desde_swap(
            segmento_swap,
            segmento_restaurado->base_fisica,
            logger
        );

        if(resultado_restauracion != 0) {
            liberar_reservas_memoria_principal(reservas);
            list_destroy(segmentos_swap);
            return KM_DESUSPENDER_PROCESO_ERROR_SWAP;
        }
    }

    for(int i = 0; i < list_size(reservas); i++) {
        t_segmento* segmento_restaurado = list_get(reservas, i);
        add_segmento_a_proceso(segmento_restaurado, pid);
    }
    pcb->suspendido = false;

    liberar_segmentos_swap_de_proceso(pid);

    list_destroy(reservas);
    list_destroy(segmentos_swap);

    return KM_DESUSPENDER_PROCESO_OK;
}



void informar_resultado_suspension(t_rta_suspension_proceso resultado, int pid, t_log* logger) {
    switch(resultado){
        case KM_SUSPENDER_PROCESO_OK:{
            log_info(logger, "## PID: %d - Proceso Suspendido", pid);
            break;
        }
        case KM_SUSPENDER_PROCESO_NO_EXISTE:{
            log_error(logger, "PID: %d - No existe el proceso a suspender", pid);
            break;
        }
        case KM_SUSPENDER_PROCESO_SWAP_NO_CONECTADO:{
            log_error(logger, "PID: %d - SWAP no conectado", pid);
            break;
        }
        case KM_SUSPENDER_PROCESO_SIN_ESPACIO_SWAP:{
            log_error(logger, "PID: %d - Sin espacio disponible en SWAP", pid);
            break;
        }
        case KM_SUSPENDER_PROCESO_ERROR_SWAP:{
            log_error(logger, "PID: %d - Error al copiar segmentos a SWAP", pid);
            break;
        }
    }
}

void informar_resultado_desuspension(t_rta_desuspension_proceso resultado, int pid, t_log* logger){
    switch(resultado){
        case KM_DESUSPENDER_PROCESO_OK:{
            log_info(logger, "## PID: %d - Proceso Desuspendido", pid);
            break;
        }
        case KM_DESUSPENDER_PROCESO_NO_EXISTE:{
            log_error(logger, "PID: %d - No existe el proceso a desuspender", pid);
            break;
        }
        case KM_DESUSPENDER_PROCESO_NO_ESTA_SUSPENDIDO: {
            log_error(logger, "PID: %d - El proceso no esta suspendido", pid);
            break;
        }
        case KM_DESUSPENDER_PROCESO_SWAP_NO_CONECTADO:{
            log_error(logger, "PID: %d - SWAP no conectado", pid);
            break;
        }
        case KM_DESUSPENDER_PROCESO_SIN_MEMORIA:{
            log_error(logger, "PID: %d - Sin memoria total para desuspender", pid);
            break;
        }
        case KM_DESUSPENDER_PROCESO_REQUIERE_COMPACTACION:{
            log_error(logger, "PID: %d - Requiere compactacion para desuspender", pid);
            break;
        }
        case KM_DESUSPENDER_PROCESO_ERROR_SWAP: {
            log_error(logger, "PID: %d - Error leyendo segmentos desde SWAP", pid);
            break;
        }
    }
}


// SWAP

int cantidad_bloques_necesarios(int size_segmento) {
    int cantidad = size_segmento / swap->size_block;

    if(size_segmento % swap->size_block !=0) {        // Siempre la cantidad de bloques tiene que ser entero
        cantidad++;
    }
    
    return cantidad;
}

t_list* reservar_bloques_swap(int cantidad_bloques) {
    t_list* bloques = list_create();

    for(int i = 0; i < cantidad_bloques_swap && list_size(bloques) < cantidad_bloques; i++) {
        if(!bloques_swap_ocupados[i]) {
            bloques_swap_ocupados[i] = true;

            int* bloque = malloc(sizeof(int));
            *bloque = i;

            list_add(bloques, bloque);
        }
    }
    
    if(list_size(bloques) != cantidad_bloques) {    // No se pudo conseguir todo los bloques que se necesitaban
            liberar_bloques_swap(bloques);          // Libera la lista, al destruye y devuelte null
            list_destroy(bloques);                  // No se pudo guardar el segmento completo, entonces libero todo lo reservado
            return NULL;                           
    }

    return bloques;
}

void liberar_bloques_swap(t_list* bloques){
    for(int i = 0; i < list_size(bloques); i++) {
        int* bloque = list_get(bloques, i);

        bloques_swap_ocupados[*bloque] = false;

        free(bloque);
    }
}

int escribir_bloque_en_swap(int nro_bloque, void* datos_bloque) {
    t_paquete* paquete = crear_paquete(OP_KM_SW_ESCRITURA_BLOQUE, crear_buffer());

    agregar_a_paquete(paquete, &nro_bloque, sizeof(int));
    agregar_a_paquete(paquete, datos_bloque, swap->size_block);

    enviar_paquete(paquete, swap->socket_conexion);
    destruir_paquete(paquete);

    int respuesta = recibir_cod_op(swap->socket_conexion);

    if(respuesta == OP_SW_KM_ESCRITURA_BLOQUE_ACK){
        return 0;
    }

    return -1;
}

int copiar_segmento_a_swap(t_segmento* segmento, t_list* bloques, t_log* logger) {
    void* buffer_segmento = malloc(segmento->size);

    if(buffer_segmento == NULL) {
        return -1;
    }

    t_acceso_memory_resultado lectura = read_physical_memory(segmento->base_fisica, segmento->size, buffer_segmento, logger);

    if(lectura != MEMORY_ACCESS_OK) {
        free(buffer_segmento);
        return -1;
    }

    int bytes_copiados = 0;

    for(int i = 0; i < list_size(bloques); i++) {
        int* nro_bloque = list_get(bloques, i);

        void* buffer_bloque = calloc(1, swap->size_block);

        if(buffer_bloque == NULL) {
            free(buffer_segmento);
            return -1;
        }

        int bytes_restantes = segmento->size - bytes_copiados;
        int bytes_a_copiar = swap->size_block;

        if(bytes_restantes < swap->size_block) {
            bytes_a_copiar = bytes_restantes;
        } else {
            bytes_a_copiar = swap->size_block;
        }

        //Copia en el buffer del bloque desde la posicion en la que me quede
        memcpy(buffer_bloque, (char*) buffer_segmento + bytes_copiados, bytes_a_copiar); 

        int resultado = escribir_bloque_en_swap(*nro_bloque, buffer_bloque);

        free(buffer_bloque);

        if(resultado != 0) {
            free(buffer_segmento);
            return -1;
        }

        bytes_copiados += bytes_a_copiar;
    }

    free(buffer_segmento);
    
    return 0;
}

t_list* obtener_segmentos_swap_de_proceso(int pid) {
    t_list* segmentos_del_proceso = list_create();

    for(int i = 0; i < list_size(tabla_segmentos_swap); i++){
        t_segmento_en_swap* segmento_swap = list_get(tabla_segmentos_swap, i);

        if(segmento_swap->pid == pid) {
            list_add(segmentos_del_proceso, segmento_swap);
        }
    }
    return segmentos_del_proceso;
}


int leer_bloque_de_swap(int nro_bloque, void* buffer_bloque) {
    t_paquete* paquete = crear_paquete(OP_KM_SW_LECTURA_BLOQUE, crear_buffer());

    agregar_a_paquete(paquete, &nro_bloque, sizeof(int));
    enviar_paquete(paquete, swap->socket_conexion);
    destruir_paquete(paquete);

    int respuesta = recibir_cod_op(swap->socket_conexion);

    if(respuesta != OP_SW_KM_LECTURA_BLOQUE_RESP) {
        return -1;
    }

    t_list* paquete_data = recibir_paquete(swap->socket_conexion);
    void* datos_bloque = list_get(paquete_data, 0);
    
    memcpy(buffer_bloque, datos_bloque, swap->size_block);

    list_destroy_and_destroy_elements(paquete_data, free);

    return 0;
}

int restaurar_segmento_desde_swap(t_segmento_en_swap* segmento_swap, int base_fisica, t_log* logger) {
    void* buffer_segmento = malloc(segmento_swap->size_segmento);

    if(buffer_segmento == NULL) {
        return -1;
    }

    int bytes_copiados = 0;

    for(int i = 0; i < list_size(segmento_swap->bloques_swap); i++) {
        int* nro_bloque = list_get(segmento_swap->bloques_swap, i);

        void* buffer_bloque = malloc(swap->size_block);

        if(buffer_bloque == NULL) {
            free(buffer_segmento);
            return -1;
        }

        int resultado_lectura = leer_bloque_de_swap(*nro_bloque, buffer_bloque);

        if(resultado_lectura != 0) {
            free(buffer_bloque);
            free(buffer_segmento);
            return -1;
        }

        int bytes_restantes = segmento_swap->size_segmento - bytes_copiados;
        int bytes_a_copiar = swap->size_block;

        if(bytes_restantes < swap->size_block) {
            bytes_a_copiar = bytes_restantes;
        }

        memcpy((char*) buffer_segmento + bytes_copiados, buffer_bloque, bytes_a_copiar);

        bytes_copiados += bytes_a_copiar;

        free(buffer_bloque);
    }

    t_acceso_memory_resultado resultado_escritura = write_physical_memory(
        base_fisica, 
        segmento_swap->size_segmento, 
        buffer_segmento, 
        logger
    );

    free(buffer_segmento);

    if(resultado_escritura != MEMORY_ACCESS_OK) {
        return -1;
    }

    return 0;
}

//Caso que falle durante la desuspension luego de haber reservado varios segmentos
void liberar_reservas_memoria_principal(t_list* reservas) {   
    for(int i =0; i < list_size(reservas); i++) {
        t_segmento* segmento = list_get(reservas, i);

        for(int k = 0; k < list_size(physical_memory->segmentos); k++) {
            t_segmento* segmento_en_memoria = list_get(physical_memory->segmentos, k);

            if(segmento_en_memoria == segmento) {
                list_remove(physical_memory->segmentos, k);

                if(physical_memory->cant_segmentos > 0) {
                    physical_memory->cant_segmentos--;
                }

                break;
            }
        }
        free(segmento);
    }
    list_destroy(reservas);
}

void destruir_segmento_en_swap(t_segmento_en_swap* segmento_swap) {
    if(segmento_swap == NULL) {
        return;
    }
    if(segmento_swap->bloques_swap != NULL) {
        liberar_bloques_swap(segmento_swap->bloques_swap);
        list_destroy(segmento_swap->bloques_swap);
    }
    free(segmento_swap);
}

void liberar_segmentos_swap_de_proceso(int pid) {
    for(int i = 0; i < list_size(tabla_segmentos_swap); i++) {
        t_segmento_en_swap* segmento_swap = list_get(tabla_segmentos_swap, i);

        if(segmento_swap->pid == pid) {
            list_remove(tabla_segmentos_swap, i);

            destruir_segmento_en_swap(segmento_swap);

            i--;
        }
    }
}

//ASIGNACION DE MEMORIA

int memoria_ocupada_total() {
    int total = 0;

    if (physical_memory == NULL || physical_memory->segmentos == NULL) {
        return 0;
    }

    for (int i = 0; i < physical_memory->cant_segmentos; i++) {
        t_segmento* seg = list_get(physical_memory->segmentos, i);

        if (seg != NULL) {
            total += seg->size;
        }
    }

    return total;
}

int memoria_libre_total() {
    if (physical_memory == NULL) {
        return 0;
    }

    return physical_memory->total_physical_memory - memoria_ocupada_total();
}

bool hay_memoria_total_para(int size_segmento) {
    return memoria_libre_total() >= size_segmento;
}


//Debe contemplar 3 casos, si el segmento libre es continuo; si no le pide a KS compactacion; si no hay espacio en Memo rechaza
//Retorna la dirección física global del hueco encontrado, o -1 si no se encontró un hueco adecuado.

int buscar_hueco_libre(int size_segmento) {
    switch(algoritmo_asignacion) {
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

    for(int i = 0; i < physical_memory->cant_segmentos; i++) {

        t_segmento* seg = list_get(physical_memory->segmentos, i);

        int hueco_size = seg->base_fisica - inicio_libre;

        if(hueco_size >= size_segmento &&
           (mejor_hueco == -1 || hueco_size < mejor_hueco)) {

            mejor_hueco = hueco_size;
            mejor_base = inicio_libre;
        }

        inicio_libre = seg->base_fisica + seg->size;
    }

    int hueco_final = physical_memory->total_physical_memory - inicio_libre;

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

    for(int i = 0; i < physical_memory->cant_segmentos; i++) {

        t_segmento* seg = list_get(physical_memory->segmentos, i);

        int hueco_size = seg->base_fisica - inicio_libre;

        if(hueco_size >= size_segmento &&
           (peor_hueco == -1 || hueco_size > peor_hueco)) {

            peor_hueco = hueco_size;
            peor_base = inicio_libre;
        }

        inicio_libre = seg->base_fisica + seg->size;
    }

    int hueco_final = physical_memory->total_physical_memory - inicio_libre;

    if(hueco_final >= size_segmento &&
       (peor_hueco == -1 || hueco_final > peor_hueco)) {

        peor_hueco = hueco_final;
        peor_base = inicio_libre;
    }

    return peor_base;
}



/*void revisar_solicitudes_pendientes(t_log* logger) {
    pthread_mutex_lock(&mutex_solicitudes_pendientes);

    for (int i = 0; i < list_size(solicitudes_pendientes_memoria); i++) {
        t_solicitud_pendiente* sp = list_get(solicitudes_pendientes_memoria, i);

        t_rta_creacion_segmento resultado =
            crear_segmento_a_proceso(sp->id_segmento, sp->size_segmento, sp->id_proceso);

        if (resultado == KM_SEGMENTO_OK) {
            log_resultado_creacion_segmento(resultado, sp->id_proceso, sp->id_segmento, sp->size_segmento, logger);
            responder_creacion_segmento(sp->socket_scheduler, sp->id_proceso, resultado);

            list_remove(solicitudes_pendientes_memoria, i);
            free(sp);
            i--; // se corrió la lista, ajustar índice
        }
        // si sigue sin entrar, se queda en la cola para el próximo evento de liberación
    }

    pthread_mutex_unlock(&mutex_solicitudes_pendientes);
}*/
//INSTRUCCIONES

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
int cargar_instrucciones_a_programa(t_programa* programa, char* path_instrucciones, t_log* logger) {

    char path_completo[512];

    snprintf(
        path_completo,
        sizeof(path_completo),
        "%s/%s",
        scripts_basepath,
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
    t_pcb_memoria* pcb = (t_pcb_memoria*) dictionary_get(diccionario_procesos, pid_str);

    if (pcb == NULL) {//si el KM no tiene ese PID en el diccionario
        log_error(logger, "No se encontró el contexto para PID: %d", pid);
        free(pid_str);
        return NULL;
    }

    log_info(logger, "Contexto de ejecución obtenido para PID: %d", pid);

    free(pid_str);

    return pcb->contexto_exec;
}


/*void actualizar_contexto_ejecucion(int pid, t_exec_context* registros_actualizados, t_log* logger) {
    char* pid_str = string_itoa(pid);
    t_pcb_memoria* pcb = (t_pcb_memoria*) dictionary_get(diccionario_procesos, pid_str);

    if (pcb == NULL) {
        log_error(logger, "No se encontró el PCB para PID: %d", pid);
        free(pid_str);
        return;
    }

    *(pcb->contexto_exec) = *(registros_actualizados);

    log_info(logger, "Contexto actualizado para PID: %d", pid);

    free(pid_str);
}*/
bool actualizar_contexto_ejecucion(int pid, t_exec_context* registros_actualizados, t_log* logger) {
    char* pid_str = string_itoa(pid);
    t_pcb_memoria* pcb = (t_pcb_memoria*)dictionary_get(diccionario_procesos, pid_str);

    if (pcb == NULL) {
        log_error(logger, "No se encontró el PCB para PID: %d", pid);
        free(pid_str);
        return false;
    }

    *(pcb->contexto_exec) = *(registros_actualizados);

    log_info(logger, "Contexto actualizado para PID: %d", pid);

    free(pid_str);
    return true;
}

//LECTURA y ESCRITURA MEMORIA EN MEMORY STICKS
//offset_stick nos puede llegar a servir para saber cuánto espacio queda dentro del stick
//Manejan lo del cruce de stick

int write_in_memory_stick(t_memory_stick* stick, int dir_fisica, void* buffer_datos, int size)
{
    if (stick == NULL || buffer_datos == NULL || size <= 0) return -1;

    pthread_mutex_lock(&mutex_solicitud_stick);

    pthread_mutex_lock(&mutex_operacion_stick);
    estado_operacion_stick = false;
    pthread_mutex_unlock(&mutex_operacion_stick);

    t_paquete* paquete = crear_paquete(OP_MS_WRITE_REQUEST, crear_buffer());

    agregar_a_paquete(paquete, &dir_fisica, sizeof(int));
    agregar_a_paquete(paquete, &size, sizeof(int));
    agregar_a_paquete(paquete, buffer_datos, size);

    enviar_paquete(paquete, stick->socket_conexion);
    destruir_paquete(paquete);

    sem_wait(&sem_operacion_stick);

    pthread_mutex_lock(&mutex_operacion_stick);
    bool escritura_exitosa = estado_operacion_stick;
    pthread_mutex_unlock(&mutex_operacion_stick);

    pthread_mutex_unlock(&mutex_solicitud_stick);

    if (escritura_exitosa) {
        return 0;
    }

    return -1;
}


int read_in_memory_stick(t_memory_stick* stick, int dir_fisica, void* buffer_salida, int size)
{
    if (stick == NULL || buffer_salida == NULL || size <= 0) return -1;

    pthread_mutex_lock(&mutex_solicitud_stick);

    pthread_mutex_lock(&mutex_operacion_stick);

    estado_operacion_stick = false;
    tamanio_datos_operacion_stick = size;

    if (datos_operacion_stick != NULL) {
        free(datos_operacion_stick);
        datos_operacion_stick = NULL;
    }

    pthread_mutex_unlock(&mutex_operacion_stick);

    t_paquete* paquete = crear_paquete(OP_MS_READ_REQUEST, crear_buffer());

    agregar_a_paquete(paquete, &dir_fisica, sizeof(int));
    agregar_a_paquete(paquete, &size, sizeof(int));

    enviar_paquete(paquete, stick->socket_conexion);
    destruir_paquete(paquete);

    sem_wait(&sem_operacion_stick);

    pthread_mutex_lock(&mutex_operacion_stick);

    bool lectura_exitosa = estado_operacion_stick && datos_operacion_stick != NULL;

    if (lectura_exitosa) memcpy(buffer_salida, datos_operacion_stick, size);

    free(datos_operacion_stick);
    datos_operacion_stick = NULL;
    tamanio_datos_operacion_stick = 0;

    pthread_mutex_unlock(&mutex_operacion_stick);
    pthread_mutex_unlock(&mutex_solicitud_stick);

    if (lectura_exitosa) {
        return 0;
    }

    return -1;
    }


 
// hace el cruce de sticks para escritura, pero usando dirección física global.
t_acceso_memory_resultado write_physical_memory(
    int dir_fisica,
    int size,
    void* buffer_datos,
    t_log* logger
) {
    if (size <= 0) {
        return MEMORY_ACCESS_ERROR;
    }

    int bytes_restantes = size;
    int offset_buffer = 0;
    int dir_fisica_actual = dir_fisica;

    while (bytes_restantes > 0) {
        t_memory_stick* stick = get_memory_stick_por_direccion(dir_fisica_actual);

        if (stick == NULL) {
            log_error(
                logger,
                "No se encontró Memory Stick para dirección física %d",
                dir_fisica_actual
            );

            return MEMORY_ACCESS_ERROR;
        }

        int offset_stick = dir_fisica_actual - stick->base_fisica;
        int espacio_disponible = stick->size_memoria - offset_stick;

        int bytes_a_escribir =
            bytes_restantes < espacio_disponible
                ? bytes_restantes
                : espacio_disponible;

        int resultado = write_in_memory_stick(
            stick,
            dir_fisica_actual,
            (char*) buffer_datos + offset_buffer,
            bytes_a_escribir
        );

        if (resultado != 0) {
            return MEMORY_ACCESS_ERROR;
        }

        dir_fisica_actual += bytes_a_escribir;
        offset_buffer += bytes_a_escribir;
        bytes_restantes -= bytes_a_escribir;
    }

    return MEMORY_ACCESS_OK;
}


t_acceso_memory_resultado read_physical_memory(
    int dir_fisica,
    int size,
    void* buffer_datos,
    t_log* logger
) {
    if (size <= 0) {
        return MEMORY_ACCESS_ERROR;
    }

    int bytes_restantes = size;
    int offset_buffer = 0;
    int dir_fisica_actual = dir_fisica;

    while (bytes_restantes > 0) {
        t_memory_stick* stick = get_memory_stick_por_direccion(dir_fisica_actual);

        if (stick == NULL) {
            log_error(
                logger,
                "No se encontró Memory Stick para dirección física %d",
                dir_fisica_actual
            );

            return MEMORY_ACCESS_ERROR;
        }

        int offset_stick = dir_fisica_actual - stick->base_fisica;
        int espacio_disponible = stick->size_memoria - offset_stick;

        int bytes_a_leer =
            bytes_restantes < espacio_disponible
                ? bytes_restantes
                : espacio_disponible;

        int resultado = read_in_memory_stick(
            stick,
            dir_fisica_actual,
            (char*) buffer_datos + offset_buffer,
            bytes_a_leer
        );

        if (resultado != 0) {
            return MEMORY_ACCESS_ERROR;
        }

        dir_fisica_actual += bytes_a_leer;
        offset_buffer += bytes_a_leer;
        bytes_restantes -= bytes_a_leer;
    }

    return MEMORY_ACCESS_OK;
}


t_acceso_memory_resultado write_in_memory(
    int pid,
    int dir_logica,
    int size,
    void* buffer_datos,
    t_log* logger
) {
    if (size <= 0) {
        return MEMORY_ACCESS_ERROR;
    }

    int id_segmento = floor(dir_logica / segment_max_size);
    int offset = dir_logica % segment_max_size;

    t_segmento* segmento = find_segmento_de_proceso(pid, id_segmento);

    if (segmento == NULL) {
        return MEMORY_ACCESS_SEG_FAULT;
    }

    if (offset + size > segmento->size) {
        return MEMORY_ACCESS_SEG_FAULT;
    }

    int dir_fisica = segmento->base_fisica + offset;

    t_acceso_memory_resultado resultado = write_physical_memory(
        dir_fisica,
        size,
        buffer_datos,
        logger
    );

    if (resultado == MEMORY_ACCESS_OK) {
        log_info(
            logger, 
            "## PID: %d - Escritura - Dir. Física: %d - Tamaño: %d", //hice que loguee por operacion, no por cada stick -->CONSULTAR
            pid,
            dir_fisica,
            size
        );
    }

    return resultado;
}

t_acceso_memory_resultado read_in_memory(int pid, int dir_logica, int size, void* buffer_datos, t_log* logger) {
    if (size <= 0) {
        return MEMORY_ACCESS_ERROR;
    }

    int id_segmento = floor(dir_logica / segment_max_size);
    int offset = dir_logica % segment_max_size;

    t_segmento* segmento = find_segmento_de_proceso(pid, id_segmento);

    if (segmento == NULL) {
        return MEMORY_ACCESS_SEG_FAULT;
    }

    if (offset + size > segmento->size) {
        return MEMORY_ACCESS_SEG_FAULT;
    }

    int dir_fisica = segmento->base_fisica + offset;

    t_acceso_memory_resultado resultado = read_physical_memory(
        dir_fisica,
        size,
        buffer_datos,
        logger
    );

    if (resultado == MEMORY_ACCESS_OK) {
        log_info(
            logger,
            "## PID: %d - Lectura - Dir. Física: %d - Tamaño: %d",
            pid,
            dir_fisica,
            size
        );
    }

    return resultado;
}

// === COMPACTACION ===
int compactar_memoria(t_log* logger) {
    int proxima_base = 0;

    list_sort(physical_memory->segmentos, segmento_menor_base);

    for (int i = 0; i < list_size(physical_memory->segmentos); i++) {
        t_segmento* segmento = list_get(physical_memory->segmentos, i);

        int base_vieja = segmento->base_fisica;
        int base_nueva = proxima_base;

        if (base_vieja == base_nueva) {
            proxima_base += segmento->size;
            continue;
        }

        void* buffer = malloc(segmento->size);

        if (buffer == NULL) {
            log_error(logger, "Error al reservar buffer para compactación");
            return -1;
        }

        t_acceso_memory_resultado lectura = read_physical_memory(
            base_vieja,
            segmento->size,
            buffer,
            logger
        );

        if (lectura != MEMORY_ACCESS_OK) {
            log_error(
                logger,
                "Error leyendo segmento PID %d SEG %d desde base física %d",
                segmento->id_proceso,
                segmento->id_segmento,
                base_vieja
            );

            free(buffer);
            return -1;
        }

        t_acceso_memory_resultado escritura = write_physical_memory(
            base_nueva,
            segmento->size,
            buffer,
            logger
        );

        if (escritura != MEMORY_ACCESS_OK) {
            log_error(
                logger,
                "Error escribiendo segmento PID %d SEG %d en base física %d",
                segmento->id_proceso,
                segmento->id_segmento,
                base_nueva
            );

            free(buffer);
            return -1;
        }

        segmento->base_fisica = base_nueva;

        log_info(
            logger,
            "Compactación - PID: %d - Segmento: %d - Base anterior: %d - Base nueva: %d",
            segmento->id_proceso,
            segmento->id_segmento,
            base_vieja,
            base_nueva
        );

        free(buffer);

        proxima_base += segmento->size;
    }

    list_sort(physical_memory->segmentos, segmento_menor_base);

    return 0;
}