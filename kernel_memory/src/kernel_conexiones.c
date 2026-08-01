#include "kernel_conexiones.h"

//Variables Globales
int modulos_permitidos[] = {MODULE_MEMORY_STICK, MODULE_SWAP, MODULE_KERNEL_SCHEDULER,MODULE_CPU};
int socket_conexion_scheduler = -1;
int siguiente_id_stick_memory = 0; //para asignar IDs incrementales únicos a las memorias conectadas.
t_list* lista_cpus_conectadas;

pthread_mutex_t mutex_cpus_conectadas = PTHREAD_MUTEX_INITIALIZER;
pthread_mutex_t mutex_physical_memory = PTHREAD_MUTEX_INITIALIZER;

int atender_cliente(int socket_cliente, t_log* logger) { //posible implementacion de la misma pero en hilos para no bloquearse por no recibir handshake de un cliente, y para poder atender a varios clientes a la vez

    // 1. Handshake: identifica y valida módulo
    int tipo_modulo = handshake_servidor(socket_cliente, logger, modulos_permitidos, sizeof(modulos_permitidos) / sizeof(int));

    if (tipo_modulo == -1) {
        log_error(logger, "Handshake fallido. Módulo no permitido o error de comunicación.");
        close(socket_cliente);
        return -1;
    }

    log_info(logger, "Handshake exitoso");
    log_info(logger, "Atendiendo cliente: %s", get_nombre_modulo(tipo_modulo));

    // 2. Reservar argumentos del hilo
    t_cliente_args* args = malloc(sizeof(t_cliente_args));
    if (args == NULL) {
        log_error(logger, "Error reservando memoria para hilo de cliente");
        close(socket_cliente);
        return -1;
    }

    args->socket_cliente = socket_cliente;
    args->logger = logger;

    // 3. Variable local del hilo
    pthread_t hilo;

    int rc;

    // 4. Crear hilo según tipo de módulo
    switch (tipo_modulo) {

        case MODULE_KERNEL_SCHEDULER:
            rc = pthread_create(&hilo, NULL, atender_kernel_scheduler, args);
            break;

        case MODULE_MEMORY_STICK:
            rc = pthread_create(&hilo, NULL, atender_memory_stick, args);
            break;

        case MODULE_SWAP:
            rc = pthread_create(&hilo, NULL, atender_swap, args);
            break;

        case MODULE_CPU:
            rc= pthread_create(&hilo, NULL, atender_cpu, args);
            break;
        default:
            log_warning(logger, "Módulo desconocido: %d", tipo_modulo);
            close(socket_cliente);
            free(args);
            return -1;
    }

    // 5. Validar creación del hilo
    if (rc != 0) {
        log_error(logger, "Error creando hilo para cliente");
        close(socket_cliente);
        free(args);
        return -1;
    }

    // 6. Desacoplar hilo (no hacemos join)
    pthread_detach(hilo);

    return 0;
}

//Funciones para manejar CREACIÓN DE SEGMENTO Y COMPACTACIÓN
t_rta_creacion_segmento manejar_compactacion(int socket_scheduler, int id_proceso, int id_segmento, int size_segmento, t_log* logger) {
    log_info(
        logger,
        "PID: %d - No hay hueco contiguo para segmento %d de tamaño %d. Se solicita compactación.",
        id_proceso,
        id_segmento,
        size_segmento
    );

    bool scheduler_listo = solicitar_desalojo_para_compactacion(socket_scheduler, id_proceso, logger);
    
    if (!scheduler_listo) return KM_SEGMENTO_SIN_MEMORIA;


    bool compactacion_ok = ejecutar_compactacion(logger);

    if (!compactacion_ok) {
        return KM_SEGMENTO_SIN_MEMORIA;
    }
    //eliminar
 log_info(logger, "=== SEGMENTOS EN MEMORIA FISICA ===");

for (int i = 0; i < list_size(physical_memory->segmentos); i++) {
    t_segmento *s = list_get(physical_memory->segmentos, i);

    log_info(
        logger,
        "PTR=%p SEG=%d PID=%d BASE=%d SIZE=%d",
        (void *)s,
        s->id_segmento,
        s->id_proceso,
        s->base_fisica,
        s->size
    );
}

    /*
    Primero se crea el segmento
    que origino la compactacion
    */
    
    t_rta_creacion_segmento resultado =
        crear_segmento_a_proceso(id_segmento, size_segmento, id_proceso);

    return resultado;

}

bool solicitar_desalojo_para_compactacion(int socket_scheduler, int id_proceso, t_log* logger) {
    (void)id_proceso; // El PID ya no es necesario para solicitar la compactación.

    enviar_cod_op(socket_scheduler, OP_KM_KS_COMPACTATION_REQUEST);

    int confirmacion = recibir_cod_op(socket_scheduler);

    if (confirmacion != OP_KS_KM_COMPACTATION_READY) {
        log_error(logger, "Kernel Scheduler no confirmó desalojo para compactación. Código recibido: %d", confirmacion);
        return false;
    }

    return true;
}

static uint64_t diferencia_ms(struct timespec inicio, struct timespec fin) {
    int64_t segundos = fin.tv_sec - inicio.tv_sec;
    int64_t nanosegundos = fin.tv_nsec - inicio.tv_nsec;

    return (uint64_t)(
        segundos * 1000 +
        nanosegundos / 1000000
    );
}


bool ejecutar_compactacion(t_log* logger) {
    struct timespec inicio;
    struct timespec fin;

    clock_gettime(CLOCK_MONOTONIC, &inicio);

    log_info(logger, "## Inicio de compactación");

    int compactacion_ok = compactar_memoria(logger);

    if (compactacion_ok != 0) {
        log_error(logger, "Error durante la compactación");
        return false;
    }

    clock_gettime(CLOCK_MONOTONIC, &fin);

    uint64_t tiempo_real_ms =
        diferencia_ms(inicio, fin);

    if (tiempo_real_ms < (uint64_t)compaction_delay) {
        uint64_t restante_ms =
            (uint64_t)compaction_delay - tiempo_real_ms;

        usleep(restante_ms * 1000);
    }

    log_info(logger, "## Fin de compactación");

    return true;
}


void notificar_fin_compactacion(int socket_scheduler, t_log* logger) {
    enviar_cod_op(socket_scheduler, OP_KM_KS_COMPACTATION_DONE);

    log_info(logger, "Kernel Scheduler notificado de fin de compactación");
}

void log_resultado_creacion_segmento(t_rta_creacion_segmento resultado, int id_proceso, int id_segmento, int size_segmento, t_log* logger) {
    switch (resultado) {
        case KM_SEGMENTO_OK:
            log_info(
                logger,
                "## PID: %d - Segmento Creado %d - Tamaño: %d",
                id_proceso,
                id_segmento,
                size_segmento
            );
            break;

        case KM_SEGMENTO_SIN_MEMORIA:
            log_error(
                logger,
                "PID: %d - No hay memoria suficiente para segmento %d de tamaño %d",
                id_proceso,
                id_segmento,
                size_segmento
            );
            break;

        case KM_SEGMENTO_PROCESO_NO_EXISTE:
            log_error(
                logger,
                "PID: %d - No existe el proceso en Kernel Memory",
                id_proceso
            );
            break;

        case KM_SEGMENTO_TAMANIO_INVALIDO:
            log_error(
                logger,
                "PID: %d - Tamaño inválido para segmento %d: %d",
                id_proceso,
                id_segmento,
                size_segmento
            );
            break;

        case KM_SEGMENTO_YA_EXISTE:
            log_error(
                logger,
                "PID: %d - Ya existe el segmento %d",
                id_proceso,
                id_segmento
            );
            break;

        case KM_SEGMENTO_REQUIERE_COMPACTACION:
            log_error(
                logger,
                "PID: %d - El segmento %d sigue requiriendo compactación luego de compactar",
                id_proceso,
                id_segmento
            );
            break;
    }
}

void responder_creacion_segmento(int socket_scheduler, int pid, t_rta_creacion_segmento resultado) {
    op_code codigo_respuesta = resultado == KM_SEGMENTO_OK ? OP_KM_KS_CREATE_SEGMENT_DONE : OP_KM_KS_CREATE_SEGMENT_FAIL;
    
    t_paquete* respuesta = crear_paquete(codigo_respuesta, crear_buffer());
   
    agregar_a_paquete(respuesta, &pid, sizeof(int));
    enviar_paquete(respuesta, socket_scheduler);
    destruir_paquete(respuesta);
}

// == Kernel Scheduler ==
void* atender_kernel_scheduler(void* args) {
    t_cliente_args* cliente_args = (t_cliente_args*) args;
    socket_conexion_scheduler = cliente_args->socket_cliente;
    t_log* logger = cliente_args->logger;


    int socket_conexion = cliente_args->socket_cliente;
    log_info(logger, "## Kernel Scheduler Conectado - FD del socket: %d", socket_conexion_scheduler);

    //Recibir y manejar solicitudes en un bucle infinito
    while (1) // ---- TODO: hacer funciones por cada case para delegar un poco y se vea mejor
    {
        int cod_op = recibir_cod_op(socket_conexion);
        if (cod_op <= 0) { // Recibe la operación del cliente
            log_error(logger, "El cliente (KERNEL SCHEDULER) se ha desconectado o ha ocurrido un error al recibir la operación.");
            close(socket_conexion);
            free(cliente_args);
            return NULL;
        }

        switch (cod_op)
        {
            //KM debe crear estruccturas internas correspondinte para ese proceso
            case OP_KS_KM_NEW_PROCESS: {
                t_list* paquete_data = recibir_paquete(socket_conexion);
                int pid = *((int*) list_get(paquete_data, 0));
                char* path_instrucciones = (char*) list_get(paquete_data, 1); //TODO: revisar si KS envia el path
                log_info(logger, "## PID: %d - Solicitud de creación de proceso con path: %s", pid, path_instrucciones);

                t_pcb_memoria* new_pcb = t_pcb_memoria_new();
                new_pcb->path_instrucciones = strdup(path_instrucciones);

                char* pid_str = string_itoa(pid);
                dictionary_put(diccionario_procesos, pid_str, new_pcb);

                t_programa* programa = t_programa_new();

                int resultado = cargar_instrucciones_a_programa(programa, new_pcb->path_instrucciones, logger);

                if (resultado != 1) {
                    log_error(logger, "Error al cargar instrucciones del proceso %d", pid);

                    dictionary_remove(diccionario_procesos, pid_str);
                    free(pid_str);

                    t_pcb_memoria_destroy(new_pcb);
                    t_programa_destroy(programa);

                    list_destroy_and_destroy_elements(paquete_data, free);
                    break;
                }

                char* pid_programa_str = string_itoa(pid);
                dictionary_put(diccionario_programas, pid_programa_str, programa);

                log_info(
                    logger,
                    "Se agregaron %d instrucciones del proceso %d al diccionario",
                    programa->cantidad,
                    pid
                );

                //LOG OBLIGATORIO !!
                log_info(logger, "## PID: %d - Proceso Creado", pid);

                t_paquete* respuesta = crear_paquete(
                    OP_KM_KS_NEW_PROCESS_DONE,
                    crear_buffer()
                );

                agregar_a_paquete(respuesta, &pid, sizeof(int));
                enviar_paquete(respuesta, socket_conexion);
                destruir_paquete(respuesta);

                list_destroy_and_destroy_elements(paquete_data, free);

                break;
            }
            case OP_KS_KM_CREATE_SEGMENT_REQUEST: {
                t_list* paquete_data = recibir_paquete(socket_conexion);
                int id_proceso = *(int*)list_get(paquete_data, 0);
                int id_segmento = *(int*)list_get(paquete_data, 1);
                int size_segmento = *(int*)list_get(paquete_data, 2);

                bool hubo_compactacion = false;

                t_rta_creacion_segmento resultado =
                    crear_segmento_a_proceso(id_segmento, size_segmento, id_proceso);

                if (resultado == KM_SEGMENTO_REQUIERE_COMPACTACION) {
                    hubo_compactacion = true;

                    resultado = manejar_compactacion(socket_conexion, id_proceso, id_segmento, size_segmento, logger);
                }

                if (resultado == KM_SEGMENTO_SIN_MEMORIA) {
                    //en vez de fallar, queda pendiente
                    log_info(logger, "## PID: %d - Sin memoria disponible para segmento %d. Solicitud pendiente", id_proceso, id_segmento);

                    t_solicitud_pendiente* sp = malloc(sizeof(t_solicitud_pendiente));
                    sp->id_proceso = id_proceso;
                    sp->id_segmento = id_segmento;
                    sp->size_segmento = size_segmento;
                    sp->socket_scheduler = socket_conexion;

                    pthread_mutex_lock(&mutex_solicitudes_pendientes);
                    list_add(solicitudes_pendientes_memoria, sp);
                    pthread_mutex_unlock(&mutex_solicitudes_pendientes);

                    list_destroy_and_destroy_elements(paquete_data, free);
                    break;  // no responde nada todavía; PID 4 se queda BLOCK esperando
                }

                log_resultado_creacion_segmento(resultado, id_proceso, id_segmento, size_segmento, logger);
                responder_creacion_segmento(socket_conexion, id_proceso, resultado);

                if (hubo_compactacion) {
                    notificar_fin_compactacion(socket_conexion, logger);
                }

                list_destroy_and_destroy_elements(paquete_data, free);
                
                char *pid_str = string_itoa(id_proceso);

                t_pcb_memoria *pcb = dictionary_get(diccionario_procesos, pid_str);
                free(pid_str);

                log_info(logger, "=== SEGMENTOS DEL PCB %d ===", id_proceso);

                for (int i = 0; i < list_size(pcb->segmentos); i++) {
                    t_segmento *s = list_get(pcb->segmentos, i);

                    log_info(
                        logger,
                        "PTR=%p SEG=%d PID=%d BASE=%d SIZE=%d",
                        (void *)s,
                        s->id_segmento,
                        s->id_proceso,
                        s->base_fisica,
                        s->size
                    );
                }
                break;

            }
            case OP_KS_KM_FREE_SEGMENT_REQUEST: {
                t_list* paquete_data = recibir_paquete(socket_conexion);

                int id_proceso = *(int*)list_get(paquete_data, 0);
                int id_segmento = *(int*)list_get(paquete_data, 1);

                t_rta_eliminacion_segmento resultado =
                    eliminar_segmento_de_proceso(id_segmento, id_proceso);

                if(resultado == KM_DELETE_SEGMENTO_OK){
                    log_info(logger, "## PID: %d - Segmento Eliminado %d", id_proceso, id_segmento);
                    revisar_solicitudes_pendientes(logger); 
                }
                else if(resultado == KM_DELETE_SEGMENTO_PROCESO_NO_EXISTE){
                    log_error(logger, "PID: %d - No existe el proceso para eliminar el segmento %d", id_proceso, id_segmento);
                }
                else if(resultado == KM_DELETE_SEGMENTO_NO_EXISTE){
                    log_error(logger, "PID: %d - No existe el segmento %d", id_proceso, id_segmento);
                }

                op_code codigo_respuesta = resultado == KM_DELETE_SEGMENTO_OK ? OP_KM_KS_FREE_SEGMENT_DONE : OP_KM_KS_FREE_SEGMENT_FAIL;
                t_paquete* respuesta = crear_paquete(codigo_respuesta, crear_buffer());
                agregar_a_paquete(respuesta, &id_proceso, sizeof(int));
                enviar_paquete(respuesta, socket_conexion);
                destruir_paquete(respuesta);

                list_destroy_and_destroy_elements(paquete_data, free);

                break;
            }
            case OP_KS_KM_FINISH_PROCESS_REQUEST: {
                t_list* paquete_data = recibir_paquete(socket_conexion);

                int pid = *((int*) list_get(paquete_data, 0));

                t_rta_finalizacion_proceso resultado = finalizar_proceso(pid);

                if(resultado == KM_FINALIZAR_PROCESO_OK) {
                    log_info(logger, "## PID: %d - Proceso Finalizado", pid);
                    revisar_solicitudes_pendientes(logger);
                }
                else if(resultado == KM_FINALIZAR_PROCESO_NO_EXISTE){
                    log_error(logger, "PID: %d - No existe el proceso a finalizar", pid);
                }

                t_paquete* respuesta = crear_paquete(OP_KM_KS_FINISH_PROCESS_RESP, crear_buffer());
                agregar_a_paquete(respuesta, &resultado, sizeof(t_rta_finalizacion_proceso));
                enviar_paquete(respuesta, socket_conexion);
                destruir_paquete(respuesta);

                list_destroy_and_destroy_elements(paquete_data, free);

                break;
            }
            case OP_KS_KM_SUSPEND_PROCESS_REQUEST: {
                t_list* paquete_data = recibir_paquete(socket_conexion);

                int pid = *((int*) list_get(paquete_data,0));

                t_rta_suspension_proceso resultado = suspender_proceso(pid, logger);

                informar_resultado_suspension(resultado, pid, logger);
                if (resultado == KM_SUSPENDER_PROCESO_OK) {
                    revisar_solicitudes_pendientes(logger);        
                }

                op_code codigo = resultado == KM_SUSPENDER_PROCESO_OK ? OP_KM_KS_SUSPEND_PROCESS_DONE : OP_KM_KS_SUSPEND_PROCESS_FAIL;
                t_paquete* respuesta = crear_paquete(codigo, crear_buffer());
                agregar_a_paquete(respuesta, &pid, sizeof(int));
                enviar_paquete(respuesta, socket_conexion);
                destruir_paquete(respuesta);

                list_destroy_and_destroy_elements(paquete_data, free);
                break;
            }
            case OP_KS_KM_UNSUSPEND_PROCESS_REQUEST: {
                t_list* paquete_data = recibir_paquete(socket_conexion);

                int pid = *((int*) list_get(paquete_data, 0));

                t_rta_desuspension_proceso resultado = desuspender_proceso(pid, logger);

                informar_resultado_desuspension(resultado, pid, logger);

                op_code codigo = resultado == KM_DESUSPENDER_PROCESO_OK ? OP_KM_KS_UNSUSPEND_PROCESS_DONE : OP_KM_KS_UNSUSPEND_PROCESS_FAIL;                
                t_paquete* respuesta = crear_paquete(codigo, crear_buffer());
                agregar_a_paquete(respuesta, &pid, sizeof(int));

                enviar_paquete(respuesta, socket_conexion);
                destruir_paquete(respuesta);

                list_destroy_and_destroy_elements(paquete_data, free);
                break;
            }
            case OP_KS_KM_MEMORY_WRITE_REQUEST: { 
                t_list* paquete_escritura = recibir_paquete(socket_conexion);

                int pid = *(int*)list_get(paquete_escritura, 0);
                int dir_fisica = *(int*)list_get(paquete_escritura, 1); //KM ya recibe la dir fisica
                int size_a_escribir = *(int*)list_get(paquete_escritura, 2);
                void* contenido = list_get(paquete_escritura, 3);

                t_acceso_memory_resultado resultado = write_physical_memory(dir_fisica, size_a_escribir, contenido, logger);

                op_code codigo_respuesta = resultado == MEMORY_ACCESS_OK ? OP_KM_KS_MEMORY_WRITE_DONE : OP_KM_KS_MEMORY_ERROR;

                if (resultado == MEMORY_ACCESS_OK) {
                    log_info(logger, "## PID: %d - Escritura - Dir. Física: %d - Tamaño: %d", pid, dir_fisica, size_a_escribir);
                }

                t_paquete* respuesta = crear_paquete(codigo_respuesta, crear_buffer());
                agregar_a_paquete(respuesta, &pid, sizeof(int));
                enviar_paquete(respuesta, socket_conexion);
                destruir_paquete(respuesta);

                list_destroy_and_destroy_elements(paquete_escritura, free);
                break;
            }
            case OP_KS_KM_MEMORY_READ_REQUEST: {
                t_list* paquete_lectura = recibir_paquete(socket_conexion);

                int pid = *(int*)list_get(paquete_lectura, 0);
                int dir_fisica = *(int*)list_get(paquete_lectura, 1);
                int size_a_leer = *(int*)list_get(paquete_lectura, 2);

                void* buffer = malloc(size_a_leer);

                t_acceso_memory_resultado resultado = read_physical_memory(dir_fisica, size_a_leer, buffer, logger);

                if (resultado == MEMORY_ACCESS_OK) {
                    log_info(logger, "## PID: %d - Lectura - Dir. Física: %d - Tamaño: %d", pid, dir_fisica, size_a_leer);

                    t_paquete* respuesta = crear_paquete(OP_KM_KS_MEMORY_READ_RESP, crear_buffer());
                    agregar_a_paquete(respuesta, &pid, sizeof(int));
                    agregar_a_paquete(respuesta, &size_a_leer, sizeof(int));
                    agregar_a_paquete(respuesta, buffer, size_a_leer);
                    enviar_paquete(respuesta, socket_conexion);
                    destruir_paquete(respuesta);
                } else {
                    t_paquete* respuesta = crear_paquete(OP_KM_KS_MEMORY_ERROR, crear_buffer());
                    agregar_a_paquete(respuesta, &pid, sizeof(int));
                    enviar_paquete(respuesta, socket_conexion);
                    destruir_paquete(respuesta);
                }

                free(buffer);
                list_destroy_and_destroy_elements(paquete_lectura, free);
                break;
            }
            default:{
                break;
            }

        }
    }

    log_info(logger, "Finalizando atención al Kernel Scheduler.");
    close(socket_conexion_scheduler);
    free(cliente_args);
    return NULL;
}


// == Memory Stick ==
void registrar_cpu_conectada(int id_cpu, int socket_cliente) {
    t_cpu_conectada* cpu = malloc(sizeof(t_cpu_conectada));
    cpu->id_cpu = id_cpu;
    cpu->socket_cliente = socket_cliente;

    pthread_mutex_lock(&mutex_cpus_conectadas);
    list_add(lista_cpus_conectadas, cpu);
    pthread_mutex_unlock(&mutex_cpus_conectadas);
}

void desregistrar_cpu_conectada(int socket_cliente) {
    pthread_mutex_lock(&mutex_cpus_conectadas);
    for (int i = 0; i < list_size(lista_cpus_conectadas); i++) {
        t_cpu_conectada* cpu = list_get(lista_cpus_conectadas, i);
        if (cpu->socket_cliente == socket_cliente) {
            list_remove(lista_cpus_conectadas, i);
            free(cpu);
            break;
        }
    }
    pthread_mutex_unlock(&mutex_cpus_conectadas);
}

void enviar_stick_a_cpu(int socket_cpu, t_memory_stick* stick, t_log* logger) {
    t_paquete* paquete = crear_paquete(OP_KM_CPU_NEW_MEMORY_STICK, crear_buffer());

    agregar_a_paquete(paquete, &stick->id, sizeof(int));
    agregar_a_paquete(paquete, stick->ip, strlen(stick->ip) + 1);
    agregar_a_paquete(paquete, stick->puerto, strlen(stick->puerto) + 1);
    agregar_a_paquete(paquete, &stick->base_fisica, sizeof(int));
    agregar_a_paquete(paquete, &stick->size_memoria, sizeof(int));

    enviar_paquete(paquete, socket_cpu);
    destruir_paquete(paquete);

    log_info(logger, "## Memory Stick %d notificado a CPU (socket %d)", stick->id, socket_cpu);
}

void enviar_lista_sticks_a_cpu(int socket_cpu, t_log* logger) {
    pthread_mutex_lock(&mutex_physical_memory);
    for (int i = 0; i < physical_memory->cant_memory_sticks; i++) {
        t_memory_stick* stick = list_get(physical_memory->lista_sticks, i);
        enviar_stick_a_cpu(socket_cpu, stick, logger);
    }
    pthread_mutex_unlock(&mutex_physical_memory);
}

void notificar_nuevo_stick_a_cpus_conectadas(t_memory_stick* stick, t_log* logger) {
    pthread_mutex_lock(&mutex_cpus_conectadas);
    for (int i = 0; i < list_size(lista_cpus_conectadas); i++) {
        t_cpu_conectada* cpu = list_get(lista_cpus_conectadas, i);
        enviar_stick_a_cpu(cpu->socket_cliente, stick, logger);
    }
    pthread_mutex_unlock(&mutex_cpus_conectadas);
}
void* atender_memory_stick(void* args) {
    t_cliente_args* cliente_args = (t_cliente_args*) args;
    int socket_cliente = cliente_args->socket_cliente;
    t_log* logger = cliente_args->logger;

    //Recibir y manejar solicitudes en un bucle infinito

    while (1)
    {
        int cod_op = recibir_cod_op(socket_cliente);
        if (cod_op <= 0) { // Recibe la operación del cliente
            log_error(logger, "El cliente (MEMORY STICK) se ha desconectado o ha ocurrido un error al recibir la operación.");
            //Avisar que se deconecto un MS:
            enviar_cod_op(socket_conexion_scheduler, OP_KM_KS_MEMORY_CORRUPTION);
            close(socket_cliente);
            free(cliente_args);
            return NULL;
        }

        switch (cod_op)
        {
        case OP_MS_REGISTER: {
            t_list* paquete_data = recibir_paquete(socket_cliente);

            char* ip_stick     = (char*) list_get(paquete_data, 0);
            char* puerto_stick = (char*) list_get(paquete_data, 1);
            int size_memory    = *((int*) list_get(paquete_data, 2));

            pthread_mutex_lock(&mutex_physical_memory);
            t_memory_stick* new_memory_stick = t_memory_stick_create(
                socket_cliente,
                ip_stick,
                puerto_stick,
                size_memory,
                physical_memory->total_physical_memory
            );
            add_memory_stick(new_memory_stick);
            pthread_mutex_unlock(&mutex_physical_memory);

            t_paquete* resp_ms = crear_paquete(OP_MS_REGISTER_RESP, crear_buffer()); //OP_MS_REGISTER_RESP, TO DO: preguntar que hace
            agregar_a_paquete(resp_ms, &new_memory_stick->id, sizeof(int));
            agregar_a_paquete(resp_ms, &new_memory_stick->base_fisica, sizeof(int));
            agregar_a_paquete(resp_ms, &new_memory_stick->size_memoria, sizeof(int));
            enviar_paquete(resp_ms, socket_cliente);
            destruir_paquete(resp_ms);

            log_info(
                logger,
                "## Memory Stick de %d bytes Conectada",
                new_memory_stick->size_memoria
            );

            log_debug(logger, "Memory Stick %d registrado - IP: %s - Puerto: %s - Base: %d",
                new_memory_stick->id,
                new_memory_stick->ip,
                new_memory_stick->puerto,
                new_memory_stick->base_fisica
            );


            /* Primero lograr que las CPUs conozcan el nuevo MS. avisar a todas las CPUs */
            notificar_nuevo_stick_a_cpus_conectadas(
                new_memory_stick,
                logger
            );

            /* Después resolver procesos que estaban esperando memoria */
            revisar_solicitudes_pendientes(logger);

            /* Finalmente informar la ampliación para desuspensiones */
            if (socket_conexion_scheduler != -1) {
                enviar_cod_op(
                    socket_conexion_scheduler,
                    OP_KM_KS_NEW_STICK_MEMORY
                );
            }
            

           list_destroy_and_destroy_elements(paquete_data, free);
            //return NULL;
            break;
        }
        case OP_MS_READ_RESP: {
            t_list* paquete_data = recibir_paquete(socket_cliente);

            pthread_mutex_lock(&mutex_operacion_stick);

            estado_operacion_stick = false;

            if (datos_operacion_stick != NULL) {
                free(datos_operacion_stick);
                datos_operacion_stick = NULL;
            }

            if (paquete_data != NULL && list_size(paquete_data) >= 1) {
                void* datos_leidos = list_get(paquete_data, 0);

                if (datos_leidos != NULL && tamanio_datos_operacion_stick > 0) {
                    datos_operacion_stick = malloc(tamanio_datos_operacion_stick);

                    if (datos_operacion_stick != NULL) {
                        memcpy(datos_operacion_stick, datos_leidos, tamanio_datos_operacion_stick);
                        estado_operacion_stick = true;
                    }
                }
            }

            pthread_mutex_unlock(&mutex_operacion_stick);

            if (paquete_data != NULL) list_destroy_and_destroy_elements(paquete_data, free);

            sem_post(&sem_operacion_stick);
            break;
        }

        case OP_MS_WRITE_DONE: {
            pthread_mutex_lock(&mutex_operacion_stick);
            estado_operacion_stick = true;
            pthread_mutex_unlock(&mutex_operacion_stick);

            sem_post(&sem_operacion_stick);
            break;
        }

        case OP_MS_READ_FAIL:
        case OP_MS_WRITE_FAIL: {
            pthread_mutex_lock(&mutex_operacion_stick);

            estado_operacion_stick = false;

            if (datos_operacion_stick != NULL) {
                free(datos_operacion_stick);
                datos_operacion_stick = NULL;
            }

            pthread_mutex_unlock(&mutex_operacion_stick);

            sem_post(&sem_operacion_stick);
            break;
        }

        default: {
            log_warning(logger, "Código de operación desconocido recibido desde Memory Stick: %d", cod_op);
            break;
        }
        }

    }

    return NULL;
}

void* atender_swap(void* args) {
    t_cliente_args* cliente_args = (t_cliente_args*) args;
    int socket_conexion = cliente_args->socket_cliente;
    t_log* logger = cliente_args->logger;

    
    //Recibir y manejar solicitudes en un bucle infinito
    
    while (1)
    {
        int cod_op = recibir_cod_op(socket_conexion);
        if (cod_op <= 0) { // Recibe la operación del cliente
            log_error(logger, "El cliente (SWAP) se ha desconectado o ha ocurrido un error al recibir la operación.");
            close(socket_conexion);
            free(cliente_args);

            return NULL;
        }

        switch (cod_op)
        {
        case OP_SW_KM_INIT: {
            t_list* paquete_data = recibir_paquete(socket_conexion);

            int* size_block_swap = list_get(paquete_data, 0);
            int* size_total_swap = list_get(paquete_data, 1);

            swap = t_swap_create(socket_conexion, *size_total_swap, *size_block_swap);
            cantidad_bloques_swap = *size_total_swap / *size_block_swap;
            bloques_swap_ocupados = calloc(cantidad_bloques_swap, sizeof(bool));

            log_info(logger, "## Swap de %d bytes Conectado - Bloques: %d - Tamaño bloque: %d", *size_total_swap, cantidad_bloques_swap, *size_block_swap);

            list_destroy_and_destroy_elements(paquete_data, free);
            free(cliente_args);
            return NULL;
        }
        default:
            break;
        }

    }
    log_info(logger, "Finalizando atención al Swap.");
    close(socket_conexion);
    free(cliente_args);
    return NULL;
}


//==== CPU ====
void* atender_cpu(void* args) {
    t_cliente_args* cliente_args = (t_cliente_args*) args;
    int socket_cliente = cliente_args->socket_cliente;
    t_log* logger = cliente_args->logger;


    int id_cpu = -1; 
    int pid_actual_cpu = -2;

    //Recibir y manejar solicitudes en un bucle infinito
    while (1)
    {
        int cod_op = recibir_cod_op(socket_cliente);
        if (cod_op == 0) { // Recibe la operación del cliente
            log_error(logger, "El cliente CPU se ha desconectado ");
            desregistrar_cpu_conectada(socket_cliente);
            close(socket_cliente);
            free(cliente_args);

            return NULL;
        }
        else if (cod_op < 0) {
            log_error(logger, "Error al recibir la operación del cliente CPU.");
            desregistrar_cpu_conectada(socket_cliente);
            close(socket_cliente);
            free(cliente_args);

            return NULL;
        }

        switch (cod_op)
        {
            case OP_CPU_KM_CPU_ID_SEND: {
                t_list* paquete_data = recibir_paquete(socket_cliente);
                id_cpu = *((int*) list_get(paquete_data, 0));
                log_info(logger, "## CPU %d Conectada", id_cpu);
                list_destroy_and_destroy_elements(paquete_data, free);

                registrar_cpu_conectada(id_cpu, socket_cliente);   //tener registro de las cpus conectadas para enviales el nuevo stick
                //posiblemente mover a una funcion:
                t_paquete* paquete=crear_paquete(OP_KM_CPU_SEGMENT_MAX_SIZE,crear_buffer());
                agregar_a_paquete(paquete,&segment_max_size,sizeof(int));
                enviar_paquete(paquete,socket_cliente);
                destruir_paquete(paquete);
                //

                enviar_lista_sticks_a_cpu(socket_cliente, logger);

                break;
            }
            // CPU pide instrucción, nos pasa como valor el PC, y le respondemos con la instrucción correspondiente a ese PC.
            case OP_CPU_KM_INSTR_REQUEST: { 
                log_info(logger, "Solicitud de instrucción recibida desde CPU");
                t_list* paquete_data = recibir_paquete(socket_cliente);
                uint32_t pid = *(uint32_t*)list_get(paquete_data, 0);
                uint32_t pc  = *(uint32_t*)list_get(paquete_data, 1);
                char* instruccion = obtener_instruccion(pid, pc, logger);
                if (instruccion == NULL) {
                    log_error(logger, "No se pudo obtener la instrucción para PID: %d, PC: %d", pid, pc);
                    //enviar_cod_op(socket_cliente, OP_KM_CPU_INSTR_REQUESTFAIL); // Aquí podríamos enviar un mensaje de error al CPU si lo deseamos.
                    list_destroy_and_destroy_elements(paquete_data, free);
                    break;
                }

                usleep(instruction_delay * 1000);

                log_info(logger, "## PID: %d - Obtener instruccion: %d - Instruccion: %s", pid, pc, instruccion);
                t_paquete* resp = crear_paquete(OP_KM_CPU_INSTR_REQUEST_RESP, crear_buffer());
                agregar_a_paquete(resp, instruccion, strlen(instruccion)+1);
                enviar_paquete(resp, socket_cliente);
                destruir_paquete(resp);

                list_destroy_and_destroy_elements(paquete_data, free);
                break;
            }

            // CPU pide contexto de ejecucion, con el PID obtenemos registros y la tabla de segmentos 
            /*case OP_CPU_KM_CONTEXT_REQUEST: { //cambiar esto en cpu
                t_list* paquete_data = recibir_paquete(socket_cliente);

                int pid = *((int*) list_get(paquete_data, 0));

                log_info(logger, "## PID: %d - Solicitud de contexto de ejecución", pid);

                char* pid_str = string_itoa(pid);
                t_pcb_memoria* pcb = dictionary_get(diccionario_procesos, pid_str);
                free(pid_str);

                if (pcb == NULL || pcb->contexto_exec == NULL) {
                    log_error(logger, "PID: %d - No existe contexto de ejecución", pid);

                    t_paquete* resp_error = crear_paquete(OP_KM_CPU_CONTEXT_REQUEST_RESP, crear_buffer());

                    int resultado = -1;
                    agregar_a_paquete(resp_error, &resultado, sizeof(int));

                    enviar_paquete(resp_error, socket_cliente);
                    destruir_paquete(resp_error);

                    list_destroy_and_destroy_elements(paquete_data, free);
                    break;
                }

                t_exec_context* contexto_exec = pcb->contexto_exec;

                t_paquete* resp = crear_paquete(OP_KM_CPU_CONTEXT_REQUEST_RESP, crear_buffer());

                
                   /Formato de respuesta:
                    [resultado,
                    pid,
                    PC, AX, BX, CX, DX, EAX, EBX, ECX, EDX, SI, DI,
                    cantidad_segmentos,
                    id_segmento, base_fisica, size,
                    id_segmento, base_fisica, size, ...]
                VER SI EXISTE UN MEJOR FORMATO

                int resultado = 1;
                agregar_a_paquete(resp, &resultado, sizeof(int));

                // PID
                agregar_a_paquete(resp, &pid, sizeof(int));

                // Registros
                agregar_a_paquete(resp, &contexto_exec->PC, sizeof(uint32_t));
                agregar_a_paquete(resp, &contexto_exec->AX, sizeof(uint8_t));
                agregar_a_paquete(resp, &contexto_exec->BX, sizeof(uint8_t));
                agregar_a_paquete(resp, &contexto_exec->CX, sizeof(uint8_t));
                agregar_a_paquete(resp, &contexto_exec->DX, sizeof(uint8_t));
                agregar_a_paquete(resp, &contexto_exec->EAX, sizeof(uint32_t));
                agregar_a_paquete(resp, &contexto_exec->EBX, sizeof(uint32_t));
                agregar_a_paquete(resp, &contexto_exec->ECX, sizeof(uint32_t));
                agregar_a_paquete(resp, &contexto_exec->EDX, sizeof(uint32_t));
                agregar_a_paquete(resp, &contexto_exec->SI, sizeof(uint32_t));
                agregar_a_paquete(resp, &contexto_exec->DI, sizeof(uint32_t));

                // Tabla de segmentos
                int cantidad_segmentos = list_size(pcb->segmentos);
                agregar_a_paquete(resp, &cantidad_segmentos, sizeof(int));

                for (int i = 0; i < cantidad_segmentos; i++) {
                    t_segmento* segmento = list_get(pcb->segmentos, i);

                    agregar_a_paquete(resp, &segmento->id_segmento, sizeof(int));
                    agregar_a_paquete(resp, &segmento->base_fisica, sizeof(int));
                    agregar_a_paquete(resp, &segmento->size, sizeof(int));
                }

                enviar_paquete(resp, socket_cliente);
                destruir_paquete(resp);

                list_destroy_and_destroy_elements(paquete_data, free);

                break;
            }*/
            case OP_CPU_KM_CONTEXT_REQUEST: {
                t_list* paquete_data = recibir_paquete(socket_cliente);

                int pid = *((int*) list_get(paquete_data, 0));

                pid_actual_cpu = pid;

                log_info(logger, "## PID: %d - Solicitud de contexto de ejecución", pid);

                t_exec_context* contexto_exec = obtener_contexto_ejecucion(pid, logger);

                if (contexto_exec == NULL) {
                    log_error(logger, "PID: %d - No existe contexto de ejecución", pid);

                    list_destroy_and_destroy_elements(paquete_data, free);
                    break;
                }

                void* contexto_serializado = serializar_t_exec_context(contexto_exec);

                int tamanio_contexto =
                    7 * sizeof(uint32_t) + 4 * sizeof(uint8_t);

                t_paquete* resp = crear_paquete(OP_KM_CPU_CONTEXT_REQUEST_RESP, crear_buffer());

                agregar_a_paquete(resp, &pid, sizeof(uint32_t));
                agregar_a_paquete(resp, contexto_serializado, tamanio_contexto);

                enviar_paquete(resp, socket_cliente);

                free(contexto_serializado);
                destruir_paquete(resp);
                list_destroy_and_destroy_elements(paquete_data, free);

                break;
            }

            // CPU nos envía el contexto actualizado, solo los registros actualizados)
            // el contexto son los registros y la tabla pero los registros si lo puede modificar la CPU. En cambio, la tabla es parte de la administracion de la memoria.  
            case OP_CPU_KM_CONTEXT_UPDATE: {
                t_list* paquete_data = recibir_paquete(socket_cliente);

                int* pid = (int*) list_get(paquete_data, 0);

                t_exec_context* exec_context = malloc(sizeof(t_exec_context));

                exec_context->PC  = *(uint32_t*) list_get(paquete_data, 1);
                exec_context->AX  = *(uint8_t*)  list_get(paquete_data, 2);
                exec_context->BX  = *(uint8_t*)  list_get(paquete_data, 3);
                exec_context->CX  = *(uint8_t*)  list_get(paquete_data, 4);
                exec_context->DX  = *(uint8_t*)  list_get(paquete_data, 5);
                exec_context->EAX = *(uint32_t*) list_get(paquete_data, 6);
                exec_context->EBX = *(uint32_t*) list_get(paquete_data, 7);
                exec_context->ECX = *(uint32_t*) list_get(paquete_data, 8);
                exec_context->EDX = *(uint32_t*) list_get(paquete_data, 9);
                exec_context->SI  = *(uint32_t*) list_get(paquete_data, 10);
                exec_context->DI  = *(uint32_t*) list_get(paquete_data, 11);

                /*actualizar_contexto_ejecucion(*pid, exec_context, logger);

                log_info(logger, "## PID: %d - Contexto de ejecución actualizado", *pid);

                free(exec_context);
                list_destroy_and_destroy_elements(paquete_data, free);
                break;*/
                bool contexto_actualizado = actualizar_contexto_ejecucion(*pid, exec_context, logger);

                if (contexto_actualizado) {
                    log_info(logger, "## PID: %d - Contexto de ejecución actualizado", *pid);
                    enviar_cod_op(socket_cliente, OP_KM_CPU_CONTEXT_UPDATE_OK);
                } else {
                    enviar_cod_op(socket_cliente, OP_KM_CPU_CONTEXT_UPDATE_FAIL);
                }

                free(exec_context);
                list_destroy_and_destroy_elements(paquete_data, free);
                break;
            }
            case OP_CPU_KM_SEGMENT_REQUEST: {
                t_list* paquete_data = recibir_paquete(socket_cliente);

                int id_segmento = *((int*) list_get(paquete_data, 0));

                int base_segmento = -1;
                int limite_segmento = 0;

                if (pid_actual_cpu == -1) {
                    log_error(
                        logger,
                        "CPU %d pidió segmento %d pero todavía no tiene PID asociado",
                        id_cpu,
                        id_segmento
                    );
                } else {
                    t_segmento* segmento = find_segmento_de_proceso(pid_actual_cpu, id_segmento);

                    if (segmento == NULL) {
                        log_error(
                            logger,
                            "PID: %d - No existe el segmento %d",
                            pid_actual_cpu,
                            id_segmento
                        );
                    } else {
                        base_segmento = segmento->base_fisica;
                        limite_segmento = segmento->size;

                        log_info(
                            logger,
                            "PID: %d - Segmento solicitado: %d - Base: %d - Limite: %d",
                            pid_actual_cpu,
                            id_segmento,
                            base_segmento,
                            limite_segmento
                        );
                    }
                }
                
                log_info(logger, "=== SEGMENTOS DEL PCB %d ===", pid_actual_cpu);
                 char* pid_str = string_itoa(pid_actual_cpu);

    t_pcb_memoria* pcb = (t_pcb_memoria*)dictionary_get(diccionario_procesos, pid_str);

for (int i = 0; i < list_size(pcb->segmentos); i++) {
    t_segmento *s = list_get(pcb->segmentos, i);

    log_info(
        logger,
        "PTR=%p SEG=%d PID=%d BASE=%d SIZE=%d",
        (void *)s,
        s->id_segmento,
        s->id_proceso,
        s->base_fisica,
        s->size
    );
}
                t_paquete* resp = crear_paquete(OP_CPU_KM_SEGMENT_REQUEST_RESP, crear_buffer());

                agregar_a_paquete(resp, &base_segmento, sizeof(int));
                agregar_a_paquete(resp, &limite_segmento, sizeof(int));

                enviar_paquete(resp, socket_cliente);

                destruir_paquete(resp);
                list_destroy_and_destroy_elements(paquete_data, free);

                break;
            }

            // CPU pide espacio libre
            case OP_CPU_KM_GET_FREE: {
                int memoria_libre = memoria_libre_total();

                t_paquete* resp = crear_paquete(OP_KM_CPU_FREE_RESP, crear_buffer());
                agregar_a_paquete(resp, &memoria_libre, sizeof(int));
                enviar_paquete(resp, socket_cliente);
                destruir_paquete(resp);

                break;
            }
        
            default:{
                log_warning(logger, "OP_CODE desconocido: %d", cod_op);
                break;
            }
        }
    }

    log_info(logger, "Finalizando atención al cpu.");
    close(socket_cliente);
    free(cliente_args);
    return NULL;
}