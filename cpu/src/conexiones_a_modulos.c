#include "cpu.h"
#include "conexiones_a_modulos.h"

extern t_list* lista_de_sticks;
extern sem_t sem_lista_de_sticks;
extern int socket_conexion_kernel_memory;
extern int socket_conexion_kernel_scheduler;
extern int index_de_stick;
int tam_max_segment;

void* conexion_kernel_memory (void* args) {
    char* ip_kernel_memory = config_get_string_value(config, "IP_KERNEL_MEMORY");
    char* puerto_kernel_memory = config_get_string_value(config, "PUERTO_KERNEL_MEMORY");

    int socket_conexion= crear_conexion(ip_kernel_memory, puerto_kernel_memory, logger);
    if(socket_conexion == -1){
        log_error(logger, "No se pudo conectar a Kernel Memory");
        return NULL;
    }
    if(handshake_cliente(MODULE_CPU, socket_conexion, logger, "Kernel Memory") == -1){
        log_error(logger, "No se pudo realizar el handshake con Kernel Memory");
        return NULL;
    }

    socket_conexion_kernel_memory = socket_conexion;

    t_paquete* paquete = crear_paquete(OP_CPU_KM_CPU_ID_SEND, crear_buffer());
    agregar_a_paquete(paquete, &id_cpu, sizeof(int));
    enviar_paquete(paquete, socket_conexion_kernel_memory);
    destruir_paquete(paquete);

    sem_post(&sem_kernel_memory_conectada);

    while (1) {
        int cod_op = recibir_cod_op(socket_conexion);
        if (cod_op == 0) { 
            log_error(logger, "El servidor (kernel_Memory) se ha desconectado ");
            close(socket_conexion);

            return NULL;
        }
        else if (cod_op < 0) {
            log_error(logger, "Error al recibir la operación del cliente Kernel Memory.");
            close(socket_conexion);

            return NULL;
        }

        switch (cod_op) {
            
            case OP_KM_CPU_CONTEXT_REQUEST_RESP: {
                //ME LLEGA EL CONTEXTO DE PROCESO (TODOS LOS REGISTROS) 
                log_info(logger, "Contexto de ejecución recibido desde Kernel Memory");
                t_list* valores = recibir_paquete(socket_conexion_kernel_memory);
                uint32_t pid = *(uint32_t*)list_get(valores, 0);
                t_exec_context* contexto_recibido = deserializar_t_exec_context(list_get(valores, 1));
                //revisar. Usar list_get()

                if (pid != g_pid_actual) {
                    log_warning(logger, "El PID recibido en la respuesta de contexto no coincide con el PID actual. Se ignorará esta respuesta.");
                    list_destroy_and_destroy_elements(valores, free);
                    break;
                }
                g_pid_actual = pid;
                actualizar_contexto_ejecucion(contexto_recibido); //actualiza el contexto de ejecución global con los registros recibidos de kernel memory.
                log_info(logger,"contexto actualizado");
                list_destroy_and_destroy_elements(valores, free);

                fetch();
                
                break;
                
            }
            case OP_KM_CPU_INSTR_REQUEST_RESP :{
                //ACA ME LLEGA EL STRING DE LA INSTRUCCION EJ; "SET AX 6"
                t_list* valores_paquete= recibir_paquete(socket_conexion_kernel_memory);
                g_instruccion_actual->nombre=(char*)list_get(valores_paquete,0);
                log_info(logger, "Instruccion recibida desde Kernel Memory: %s", g_instruccion_actual->nombre);

                g_instruccion_actual->tokens = separarEnTokens(g_instruccion_actual->nombre);
                list_destroy(valores_paquete);
                decode();
                incrementarPC();

                char* nombre_instruccion = list_get(g_instruccion_actual->tokens, 0);
                char* parametros = string_new();

                for (int i = 1; i < list_size(g_instruccion_actual->tokens); i++) {
                    if (i > 1) string_append(&parametros, " ");
                    string_append(&parametros, list_get(g_instruccion_actual->tokens, i));
                }

                if (list_size(g_instruccion_actual->tokens) > 1) {
                    log_info(logger, "## PID: %d - Ejecutando: %s - %s", g_pid_actual, nombre_instruccion, parametros);
                } else {
                    log_info(logger, "## PID: %d - Ejecutando: %s", g_pid_actual, nombre_instruccion);
                }

                free(parametros);

                execute();
                check_interrupt();
                
                //SI HAY INTERRUPCION NO SE REALIZA FETCH
                //VIENE OTRO PROCESO              
               break;
            } 
            /* AHORA MMU CONSUME LA RTA PERO LO DEJO POR LAS DUDAS
            case OP_CPU_KM_SEGMENT_REQUEST_RESP: { 
                //Kernel Memory enviaba la base y el límite, pero CPU no tenía ningún case para recibirlos. Por eso la CPU quedaba frenada para siempre en sem_wait(&sem_respuesta_segmento).
                t_list* recibido = recibir_paquete(socket_conexion_kernel_memory);

                base = *(int*)list_get(recibido, 0);
                limite = *(int*)list_get(recibido, 1);

                list_destroy_and_destroy_elements(recibido, free);

                sem_post(&sem_respuesta_segmento);
                break;
            }*/
            case OP_KM_CPU_NEW_MEMORY_STICK: {
                t_list* recibido = recibir_paquete(socket_conexion_kernel_memory);
                t_memory_stick* stick_nuevo = malloc(sizeof(t_memory_stick));

                stick_nuevo->id = *(int*) list_get(recibido, 0);
                stick_nuevo->ip = strdup((char*) list_get(recibido, 1));
                stick_nuevo->puerto = strdup((char*) list_get(recibido, 2));
                stick_nuevo->base_fisica = *(int*) list_get(recibido, 3);
                stick_nuevo->size = *(int*) list_get(recibido, 4);
                stick_nuevo->socket_conexion = -1;
                stick_nuevo->activo = false;

                if (conectar_a_stick_con_reintentos(stick_nuevo) == -1) {
                    log_error(logger, "No se pudo conectar al Memory Stick %d", stick_nuevo->id);
                   
                    free(stick_nuevo->ip);
                    free(stick_nuevo->puerto);
                    free(stick_nuevo);
                    list_destroy_and_destroy_elements(recibido, free);
                    break;
                }
        
                list_add(lista_sticks, stick_nuevo);
                log_info(
                    logger,
                    "Memory Stick %d agregado - IP: %s - Puerto: %s - Base: %d - Tamaño: %d",
                    stick_nuevo->id,
                    stick_nuevo->ip,
                    stick_nuevo->puerto,
                    stick_nuevo->base_fisica,
                    stick_nuevo->size
                );
                list_destroy_and_destroy_elements(recibido, free);
                break;
            }
            case OP_KM_CPU_SEGMENT_MAX_SIZE: {
                t_list* recibido = recibir_paquete(socket_conexion_kernel_memory);
                tam_max_segment = *(int*)list_get(recibido, 0);
                list_destroy_and_destroy_elements(recibido, free);
                break;
            }
            default:{
                log_warning(logger, "Código de operación desconocido recibido: %d", cod_op);
                break;
            }
                
        }



    }
    

}



//Cuando KM informa de un nuevo Stick, CPU se conecta y guarda el socket
int conectar_a_stick(t_memory_stick* stick_actual) {
    int socket = crear_conexion(
        stick_actual->ip,
        stick_actual->puerto,
        logger
    );

    if (socket == -1) {
        log_error(
            logger,
            "No se pudo conectar al Memory Stick %d (%s:%s)",
            stick_actual->id,
            stick_actual->ip,
            stick_actual->puerto
        );
        return -1;
    }

    if (handshake_cliente(MODULE_CPU, socket, logger, "Memory Stick") == -1) {
        log_error(logger, "No se pudo hacer handshake con Memory Stick %d", stick_actual->id);
        close(socket);
        return -1;
    }

    t_paquete* paquete = crear_paquete(OP_MS_REGISTER, crear_buffer());
    agregar_a_paquete(paquete, &id_cpu, sizeof(int));
    enviar_paquete(paquete, socket);
    destruir_paquete(paquete);

    stick_actual->socket_conexion = socket;
    stick_actual->activo = true;

    log_info(
        logger,
        "CPU conectada al Memory Stick %d",
        stick_actual->id
    );

    return 1;
}

int conectar_a_stick_con_reintentos(t_memory_stick* stick_actual)
{
    const int cantidad_intentos = 10;
    const useconds_t espera_entre_intentos = 100000; // 100 ms

    for (int intento = 1; intento <= cantidad_intentos; intento++) {

        if (conectar_a_stick(stick_actual) != -1) {
            return 1;
        }

        if (intento < cantidad_intentos) {
            log_warning(
                logger,
                "Reintentando conexión al Memory Stick %d - Intento %d de %d",
                stick_actual->id,
                intento + 1,
                cantidad_intentos
            );

            usleep(espera_entre_intentos);
        }
    }

    log_error(
        logger,
        "No se pudo conectar al Memory Stick %d después de %d intentos",
        stick_actual->id,
        cantidad_intentos
    );

    return -1;
}



void* conexion_kernel_scheduler (void* args) {
    char* ip_kernel_scheduler = config_get_string_value(config, "IP_KERNEL_SCHEDULER");
    char* puerto_kernel_scheduler = config_get_string_value(config, "PUERTO_KERNEL_SCHEDULER");

    int socket_conexion= crear_conexion(ip_kernel_scheduler, puerto_kernel_scheduler, logger);
    if(socket_conexion == -1){
        log_error(logger, "No se pudo conectar a Kernel Scheduler");
        return NULL;
    }
    if(handshake_cliente(MODULE_CPU, socket_conexion, logger, "Kernel Scheduler") == -1){
        log_error(logger, "No se pudo realizar el handshake con Kernel Scheduler");
        return NULL;
    }
    socket_conexion_kernel_scheduler = socket_conexion;

    //envio del id del cpu
    t_paquete* paquete = crear_paquete(OP_CPU_KS_CPU_ID_SEND,crear_buffer());
    agregar_a_paquete(paquete,&id_cpu,sizeof(int));
    enviar_paquete(paquete,socket_conexion_kernel_scheduler);

    int pid_actual;//variable necesaria para manejar en caso de que se pida contexto, sucedda interrupcion, se cambie de procesos, llega contexto viejo.
    while (1) {
        int cod_op = recibir_cod_op(socket_conexion);
        if (cod_op <= 0) { 
            log_error(logger, "El servidor (kernel_scheduler) se ha desconectado o ha ocurrido un error al recibir la operación.");
            close(socket_conexion);

            return NULL;
        }

        switch (cod_op) {
            case OP_KS_CPU_DISPATCH: { //
                //pthread_mutex_lock(&mutex_aceptar_dispatch);

                //Primero consumimos todo el paquete del socket y recién después esperamos a que la CPU pueda aceptar el proceso.                
                t_list* valores = recibir_paquete(socket_conexion);
                if (list_size(valores) < 1) {
                        log_error(logger, "Dispatch recibido sin PID");
                        list_destroy_and_destroy_elements(valores, free);
                        break;
                    }

                int pid_recibido = *(int*)list_get(valores, 0);
                list_destroy_and_destroy_elements(valores, free);

                sem_wait(&sem_aceptar_dispatch);

                pid_actual = pid_recibido;
                g_pid_actual = (uint32_t)pid_actual;
                
                log_info(logger, "PID a ejecutar: %d", pid_actual);

                sem_wait(&sem_kernel_memory_conectada);
                sem_post(&sem_kernel_memory_conectada);
                //Se vuelve a hacer sem_post inmediatamente porque no queremos consumir definitivamente el permiso
                // todos los futuros dispatch deben poder comprobar que Kernel Memory continúa conectado.

                t_paquete* request = crear_paquete(OP_CPU_KM_CONTEXT_REQUEST, crear_buffer());
                agregar_a_paquete(request, &g_pid_actual, sizeof(int));
                enviar_paquete(request, socket_conexion_kernel_memory); //avisamos a kernel memory que el cpu necesita el contexto de ejecución del proceso.
                //list_destroy_and_destroy_elements(valores, free);
                destruir_paquete(request);
                break;
            }
            case OP_KS_CPU_INTERRUPT_QUANTUM: {
                t_list* valores = recibir_paquete(socket_conexion); //Consume paquete
                int pid_interrumpido = *(int*)list_get(valores, 0);

                if ((uint32_t)pid_interrumpido == g_pid_actual) {
                    motivo_de_interrupcion = INTERRUPT_QUANTUM;
                }

                list_destroy_and_destroy_elements(valores, free);
                break;
            }
            case OP_KS_CPU_INTERRUPT_PREEMPTION: { 
                t_list* lista = recibir_paquete(socket_conexion); 

                if (list_size(lista) < 1) {
                    log_error(logger, "Interrupción por prioridad recibida sin PID");
                    list_destroy_and_destroy_elements(lista, free);
                    break;
                }

                best_pid = *(int*)list_get(lista, 0);
                motivo_de_interrupcion = INTERRUPT_PREEMPTION;

                log_info(logger, "Interrupción por prioridad recibida: PID actual %u, próximo PID %u", g_pid_actual, best_pid);

                list_destroy_and_destroy_elements(lista, free);
                break;
            }
            case OP_KS_CPU_INTERRUPT_COMPACTATION: {
                motivo_de_interrupcion = INTERRUPT_COMPACTATION;
                break;
            }
            
            
            default: {
                log_warning(logger, "Código de operación desconocido recibido: %d", cod_op);
               
                break;
            }
                
        }
    }
}

int enviar_contexto_a_kernel_memory() {
    t_paquete* paquete = crear_paquete(OP_CPU_KM_CONTEXT_UPDATE, crear_buffer());
    
    agregar_a_paquete(paquete, &g_pid_actual, sizeof(int));
    agregar_a_paquete(paquete, &g_contexto_ejecucion->PC, sizeof(uint32_t));
    agregar_a_paquete(paquete, &g_contexto_ejecucion->AX, sizeof(uint8_t));
    agregar_a_paquete(paquete, &g_contexto_ejecucion->BX, sizeof(uint8_t));
    agregar_a_paquete(paquete, &g_contexto_ejecucion->CX, sizeof(uint8_t));
    agregar_a_paquete(paquete, &g_contexto_ejecucion->DX, sizeof(uint8_t));
    agregar_a_paquete(paquete, &g_contexto_ejecucion->EAX, sizeof(uint32_t));
    agregar_a_paquete(paquete, &g_contexto_ejecucion->EBX, sizeof(uint32_t));
    agregar_a_paquete(paquete, &g_contexto_ejecucion->ECX, sizeof(uint32_t));
    agregar_a_paquete(paquete, &g_contexto_ejecucion->EDX, sizeof(uint32_t));
    agregar_a_paquete(paquete, &g_contexto_ejecucion->SI, sizeof(uint32_t));
    agregar_a_paquete(paquete, &g_contexto_ejecucion->DI, sizeof(uint32_t));

    enviar_paquete(paquete, socket_conexion_kernel_memory);
    destruir_paquete(paquete);

    int respuesta = recibir_cod_op(socket_conexion_kernel_memory);

    if (respuesta != OP_KM_CPU_CONTEXT_UPDATE_OK) {
        log_error(logger, "Kernel Memory no pudo actualizar el contexto del PID %u", g_pid_actual);
        return 0;
    }
    return 1;
}

void devolver_motivo_interrupcion_a_ks(int motivo_de_interrupcion){
    switch (motivo_de_interrupcion)
    {
    case INTERRUPT_QUANTUM:{
        t_paquete* paquete = crear_paquete(OP_CPU_KS_INTERRUPT_QUANTUM,crear_buffer());
        agregar_a_paquete(paquete,&g_pid_actual,sizeof(uint32_t));
        enviar_paquete(paquete,socket_conexion_kernel_scheduler);
        destruir_paquete(paquete);
        break;
    }
    case INTERRUPT_PREEMPTION:{
        t_paquete* paquete = crear_paquete(OP_CPU_KS_INTERRUPT_PREEMPTION,crear_buffer());
        agregar_a_paquete(paquete,&g_pid_actual,sizeof(uint32_t));
        agregar_a_paquete(paquete,&best_pid,sizeof(uint32_t));
        enviar_paquete(paquete,socket_conexion_kernel_scheduler);
        destruir_paquete(paquete);
        break;
    }
    case INTERRUPT_COMPACTATION:{
        t_paquete* paquete = crear_paquete(OP_CPU_KS_INTERRUPT_COMPACTATION,crear_buffer());
        agregar_a_paquete(paquete,&g_pid_actual,sizeof(uint32_t));
        enviar_paquete(paquete,socket_conexion_kernel_scheduler);
        destruir_paquete(paquete);
        break;
    }
    case INTERRUPT_SEG_FAULT: {
        t_paquete* paquete = crear_paquete(OP_CPU_KS_SEG_FAULT, crear_buffer());
        agregar_a_paquete(paquete, &g_pid_actual, sizeof(uint32_t));
        enviar_paquete(paquete, socket_conexion_kernel_scheduler);
        destruir_paquete(paquete);
        break;
    }
    default:
        break;
    }
}