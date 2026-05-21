#include "kernel_conexiones.h"
#include "kernel_memory.h"


extern t_swap* swap; // Declaración externa de la variable global swap, para poder usarla en este archivo.
int modulos_permitidos[] = {MODULE_MEMORY_STICK, MODULE_SWAP, MODULE_KERNEL_SCHEDULER,MODULE_CPU};

int atender_cliente(int socket_cliente, t_log* logger);


int socket_cliente_scheduler; // Variable global para almacenar el socket del Kernel Scheduler

void* atender_kernel_scheduler(void* args);
void* atender_memory_stick(void* args);
void* atender_swap(void* args);
void* atender_cpu(void* args);


int atender_cliente(int socket_cliente, t_log* logger) { //posible implementacion de la mismapero en hilos para no bloquearse por no recibir handshake de un cliente, y para poder atender a varios clientes a la vez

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



void* atender_kernel_scheduler(void* args) {
    t_cliente_args* cliente_args = (t_cliente_args*) args;
    socket_cliente_scheduler = cliente_args->socket_cliente;
    t_log* logger = cliente_args->logger;

    // log_info(logger, "Atendiendo al Kernel Scheduler..."); REDUNDANTE ****************
    int socket_cliente = cliente_args->socket_cliente;

    // Aquí iría la lógica específica para manejar las solicitudes del Kernel Scheduler.

    while (1)
    {
        int cod_op = recibir_cod_op(socket_cliente);
        if (cod_op <= 0) { // Recibe la operación del cliente
            log_error(logger, "El cliente (MEMORY STICK) se ha desconectado o ha ocurrido un error al recibir la operación.");
            close(socket_cliente);
            free(cliente_args);

            //avisar a kernel scheduler que se desconectó la memoria.

            enviar_cod_op(socket_cliente_scheduler, 1); //Código de operación para desconexión de memoria //Revisar
            return NULL;
        }

        switch (cod_op)
        {
            case OP_KS_KM_NEW_PROCESS:
            {//Kernel_scheduler nos informa un nuevo proceso y nos pasa como valor el PID y el path de las instrucciones, para que podamos agregarlo a nuestro diccionario de procesos en memoria.

            
                t_list* valores_paquete = recibir_paquete(socket_cliente);
                t_pcb_memoria* pcb = malloc(sizeof(t_pcb_memoria));

                int pid = *((int*)list_get(valores_paquete,0));
                char* path_instrucciones = strdup((char*)list_get(valores_paquete,1));
                
                pcb->path_instrucciones = path_instrucciones;
                dictionary_put(diccionario_procesos, string_itoa(pid), pcb); // se agrega al diccionario con el PID como clave, y el PCB como valor.
                agregar_instrucciones_a_diccionario(pid, path_instrucciones, logger); // función para agregar las instrucciones del proceso al diccionario de instrucciones, con el PID como clave y la lista de instrucciones como valor.
                list_destroy_and_destroy_elements(valores_paquete, free);
                break;
            }
            default:
                break;
        }

    }

    log_info(logger, "Finalizando atención al Kernel Scheduler.");
    close(socket_cliente_scheduler);
    free(cliente_args);
    return NULL;
}

void* atender_memory_stick(void* args) {
    t_cliente_args* cliente_args = (t_cliente_args*) args;
    int socket_cliente = cliente_args->socket_cliente;
    t_log* logger = cliente_args->logger;

    //log_info(logger, "Atendiendo al Memory Stick...");

    while (1)
    {
        int cod_op = recibir_cod_op(socket_cliente);
        if (cod_op <= 0) { // Recibe la operación del cliente
            log_error(logger, "El cliente (MEMORY STICK) se ha desconectado o ha ocurrido un error al recibir la operación.");
            close(socket_cliente);
            free(cliente_args);

            //avisar a kernel scheduler que se desconectó la memoria.

            enviar_cod_op(socket_cliente_scheduler, 1); //Código de operación para desconexión de memoria //Revisar
            return NULL;
        }

        switch (cod_op)
        {
        case OP_MS_KM_SIZE: //tamaño de memoria disponible del memory stick, lo agregamos a la lista.
            //el ID de la memoria sera su posición en la lista, o sea, el número de memoria que es (primera memoria conectada es ID 0, segunda memoria conectada es ID 1, etc).
            t_list* valores_paquete = recibir_paquete(socket_cliente);
            agregar_memoria_a_lista(valores_paquete, logger, socket_cliente);
            list_destroy_and_destroy_elements(valores_paquete, free);
            log_info(logger, "## Memory Stick de <TAMAÑO> bytes Conectada");
            break;
        
        default:
            break;
        }

    }
    

    



    // Aquí iría la lógica específica para manejar las solicitudes del Kernel Scheduler.

    //------------------------

    log_info(logger, "Finalizando atención al Memory Stick.");
    close(socket_cliente);
    free(cliente_args);
    return NULL;
}

void* atender_swap(void* args) {
    t_cliente_args* cliente_args = (t_cliente_args*) args;
    int socket_conexion = cliente_args->socket_cliente;
    t_log* logger = cliente_args->logger;


    // Aquí iría la lógica específica para manejar las solicitudes del Kernel Scheduler.
    while (1)
    {
        int cod_op = recibir_cod_op(socket_conexion);
        if (cod_op <= 0) { // Recibe la operación del cliente
            log_error(logger, "El cliente (SWAP) se ha desconectado o ha ocurrido un error al recibir la operación.");
            close(socket_conexion);
            free(cliente_args);

            //avisar a kernel scheduler que se desconectó la memoria.

            enviar_cod_op(socket_cliente_scheduler, 1); //Código de operación para desconexión de memoria //Revisar
            return NULL;
        }

        switch (cod_op)
        {
        case OP_SW_KM_SIZE:{ //recibe tamaño bloque y tamaño total.
            t_list* valores_paquete = recibir_paquete(socket_conexion);
            int* size_total_swap = list_get(valores_paquete,0);
            int* size_block_swap = list_get(valores_paquete,1);
            swap = malloc(sizeof(t_swap));
            swap->socket_conexion = socket_conexion;
            swap->size_total = *size_total_swap;
            swap->size_block = *size_block_swap;
            log_info(logger, "## Swap de %d bytes Conectado", *size_total_swap);
            list_destroy_and_destroy_elements(valores_paquete, free);
            break;   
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

void* atender_cpu(void* args) {
    t_cliente_args* cliente_args = (t_cliente_args*) args;
    int socket_cliente = cliente_args->socket_cliente;
    t_log* logger = cliente_args->logger;


    // Aquí iría la lógica específica para manejar las solicitudes del CPU.

    while (1)
    {
        int cod_op = recibir_cod_op(socket_cliente);
        if (cod_op <= 0) { // Recibe la operación del cliente
            log_error(logger, "El cliente CPU se ha desconectado o ha ocurrido un error al recibir la operación.");
            close(socket_cliente);
            free(cliente_args);

            //avisar a kernel scheduler que se desconectó la memoria.

            enviar_cod_op(socket_cliente_scheduler, 1); //Código de operación para desconexión de memoria //Revisar*************
            // quizas sea mejor definir un enum para la desconecion y pasarlo por parametro.
            return NULL;
        }

        switch (cod_op)
        {
            
            case OP_CPU_KM_INSTR_REQUEST: { // CPU pide instrucción, nos pasa como valor el PC, y le respondemos con la instrucción correspondiente a ese PC.
                t_list* valores = recibir_paquete(socket_cliente);
                int pid = *(int*)list_get(valores, 0);
                int pc  = *(int*)list_get(valores, 1);
                char* instruccion = obtener_instruccion(pid, pc, logger);
                if (instruccion == NULL) {
                    log_error(logger, "No se pudo obtener la instrucción para PID: %d, PC: %d", pid, pc);
                    //enviar_cod_op(socket_cliente, OP_KM_CPU_INSTR_REQUESTFAIL); // Aquí podríamos enviar un mensaje de error al CPU si lo deseamos.
                    list_destroy_and_destroy_elements(valores, free);
                    break;
                }
                log_info(logger, "## PID: %d - Obtener instruccion: %d - Instruccion: %s", pid, pc, instruccion);

                t_paquete* resp = crear_paquete(OP_KM_CPU_INSTR_REQUEST_RESP, crear_buffer());
                agregar_a_paquete(resp, instruccion, strlen(instruccion) + 1);
                enviar_paquete(resp, socket_cliente);
                destruir_paquete(resp);

                list_destroy_and_destroy_elements(valores, free);
                break;
            }
   
            case OP_CPU_KM_CONTEXT_REQUEST: { // CPU pide contexto de ejecucion, nos pasa como valor el PID, y le respondemos con los registros.
                t_list* valores = recibir_paquete(socket_cliente);

                int pid = *(int*)list_get(valores, 0);
                t_registros_cpu* registros = obtener_contexto_ejecucion(pid, logger);
                t_paquete* resp = crear_paquete(OP_KM_CPU_CONTEXT_REQUEST_RESP, crear_buffer());
                agregar_a_paquete(resp, registros, sizeof(t_registros_cpu));
                enviar_paquete(resp, socket_cliente);
                destruir_paquete(resp);
                list_destroy_and_destroy_elements(valores, free);
                break;
            }


/*
            case 4:{
                // CPU nos envía el contexto actualizado (los registros actualizados) debido a una interrupcion.
                t_list* valores_paquete = recibir_paquete(socket_cliente);
                int* pid = list_get(valores_paquete,0);
                t_registros_cpu* registros_actualizados = list_get(valores_paquete,1);//REVISAR SI ESTÁ BIEN O SI HAY QUE HACER UN CAST O ALGO ASÍ, DEPENDE DE CÓMO SE ENVÍE DESDE EL CPU
                log_info(logger, "Contexto actualizado recibido del CPU para PID: %d", *pid);
                actualizar_contexto_ejecucion(*pid, registros_actualizados, logger);//Implementar funcion.
                list_destroy_and_destroy_elements(valores_paquete, free);  
                break;
            }*/

            case OP_CPU_KM_SET_CONTEXTO: {// CPU nos envía el contexto actualizado (los registros actualizados) debido a una interrupcion.
                t_list* valores = recibir_paquete(socket_cliente);
                int pid = *(int*)list_get(valores, 0);
                t_registros_cpu* regs = list_get(valores, 1);
                actualizar_contexto_ejecucion(pid, regs, logger);
                enviar_cod_op(socket_cliente_scheduler, OP_KM_CPU_SET_CONTEXTO_DONE); //avisamos al kernel scheduler que se actualizó el contexto, para que pueda actualizarlo también en su diccionario.
            
                list_destroy_and_destroy_elements(valores, free);
                break;
                }
            // CPU pide espacio libre (MOCK)
            
            case OP_CPU_KM_GET_FREE: {
                int memoria_libre_mock = 1024; // valor fijo

                t_paquete* resp = crear_paquete(OP_KM_CPU_FREE_RESP, crear_buffer());
                agregar_a_paquete(resp, &memoria_libre_mock, sizeof(int));
                enviar_paquete(resp, socket_cliente);
                destruir_paquete(resp);

                break;
                }

            // Lectura (MOCK → solo OK)
            case OP_KS_KM_READ: {
                t_list* valores = recibir_paquete(socket_cliente);
                list_destroy_and_destroy_elements(valores, free);

                t_paquete* resp = crear_paquete(OP_KM_KS_READ_RESP, crear_buffer());
                enviar_paquete(resp, socket_cliente);
                destruir_paquete(resp);

                break;
    }

              // Escritura (MOCK → solo OK)
            case OP_KS_KM_WRITE: {
                t_list* valores = recibir_paquete(socket_cliente);
                list_destroy_and_destroy_elements(valores, free);

                t_paquete* resp = crear_paquete(OP_KM_KS_WRITE_DONE, crear_buffer());
                enviar_paquete(resp, socket_cliente);
                destruir_paquete(resp);

             break;
    }
            default:
                log_warning(logger, "Opcode desconocido: %d", cod_op);
                break;
        }
    }
    

    log_info(logger, "Finalizando atención al cpu.");
    close(socket_cliente);
    free(cliente_args);
    return NULL;
}
