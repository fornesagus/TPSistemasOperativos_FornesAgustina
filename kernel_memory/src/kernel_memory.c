#include "kernel_memory.h"

int modulos_permitidos[] = {MODULE_MEMORY_STICK, MODULE_SWAP, MODULE_KERNEL_SCHEDULER,MODULE_CPU};
int atender_cliente(int socket_cliente, t_log* logger);
int socket_cliente_scheduler; // Variable global para almacenar el socket del Kernel Scheduler
t_list* lista_memorias; // Lista para almacenar las memorias conectadas
t_dictionary* diccionario_procesos; // Diccionario para almacenar los "PCB" de los procesos en memoria, con el PID como clave.
t_dictionary* diccionario_programas; // Diccionario para almacenar las instrucciones de cada proceso, con el PID como clave.

char* PATH_BASE;
void* atender_kernel_scheduler(void* args);
void* atender_memory_stick(void* args);
void* atender_swap(void* args);
void* atender_cpu(void* args);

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

    int servidor = iniciar_servidor(logger, "MEMORIA", NULL, puerto);

    if(servidor == -1){
        log_error(logger, "Error iniciando servidor de memoria");
        return EXIT_FAILURE;
    }

    log_info(logger, "Kernel Memory listo para recibir conexiones");

    lista_memorias = list_create();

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

    // Aquí iría la lógica específica para manejar las solicitudes del Kernel Scheduler.

    while (1)
    {
        int cod_op = recibir_operacion(socket_cliente, logger);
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
            case 2:{//Kernel_scheduler nos informa un nuevo proceso y nos pasa como valor el PID y el path de las instrucciones, para que podamos agregarlo a nuestro diccionario de procesos en memoria.

            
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

    log_info(logger, "## Memory Stick de <TAMAÑO> bytes Conectada");

    while (1)
    {
        int cod_op = recibir_operacion(socket_cliente, logger);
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
        case 2: //tamaño de memoria disponible del memory stick, lo agregamos a la lista.
            //el ID de la memoria sera su posición en la lista, o sea, el número de memoria que es (primera memoria conectada es ID 0, segunda memoria conectada es ID 1, etc).
            t_list* valores_paquete = recibir_paquete(socket_cliente);
            agregar_memoria_a_lista(valores_paquete, logger);
            list_destroy_and_destroy_elements(valores_paquete, free);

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
    int socket_cliente = cliente_args->socket_cliente;
    t_log* logger = cliente_args->logger;

    /// log_info(logger, "Atendiendo al Swap...");************ no hace falkta creo

    // Aquí iría la lógica específica para manejar las solicitudes del Kernel Scheduler.

    //------------------------

    log_info(logger, "Finalizando atención al Swap.");
    close(socket_cliente);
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
        int cod_op = recibir_operacion(socket_cliente, logger);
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
            case 2:{ // CPU pide instrucción, nos pasa como valor el PC, y le respondemos con la instrucción correspondiente a ese PC.
                t_list* valores_paquete = recibir_paquete(socket_cliente);
                int pc = *(int*)list_get(valores_paquete,0);
                int pid = *(int*)list_get(valores_paquete,1);
                log_info(logger, "PC recibido del CPU: %d", pc);
                char* instruccion = obtener_instruccion(pid, pc, logger);
                enviar_intruccion_a_cpu(socket_cliente, logger, instruccion);
                list_destroy_and_destroy_elements(valores_paquete, free);
                break;

            }
            case 3:{
                // CPU pide contexto de ejecucion, nos pasa como valor el PID, y le respondemos con los registros.
                t_list* valores_paquete = recibir_paquete(socket_cliente);
                int pid = *(int*)list_get(valores_paquete,0);
                log_info(logger, "PID recibido del CPU: %d", pid);
                t_registros_cpu* registros = obtener_contexto_ejecucion(pid, logger);
                enviar_contexto_a_cpu(socket_cliente, logger, registros);
                list_destroy_and_destroy_elements(valores_paquete, free);  
                break;
            }
            case 4:{
                // CPU nos envía el contexto actualizado (los registros actualizados) debido a una interrupcion.
                t_list* valores_paquete = recibir_paquete(socket_cliente);
                int* pid = list_get(valores_paquete,0);
                t_registros_cpu* registros_actualizados = list_get(valores_paquete,1);//REVISAR SI ESTÁ BIEN O SI HAY QUE HACER UN CAST O ALGO ASÍ, DEPENDE DE CÓMO SE ENVÍE DESDE EL CPU
                log_info(logger, "Contexto actualizado recibido del CPU para PID: %d", *pid);
                actualizar_contexto_ejecucion(*pid, registros_actualizados, logger);//Implementar funcion.
                list_destroy_and_destroy_elements(valores_paquete, free);  
                break;
            }
                
            default:
                break;
        }
    }
    

    log_info(logger, "Finalizando atención al cpu.");
    close(socket_cliente);
    free(cliente_args);
    return NULL;
}

agregar_memoria_a_lista(t_list* valores_paquete, t_log* logger) {
    int* cantidad_memoria= list_get(valores_paquete,0);
    /* t_memory_stick* memoria = malloc(sizeof(t_memory_stick));
    memoria->cantidad_memoria = *cantidad_memoria;
    list_add(lista_memorias, memoria); */
    log_info(logger, "Memoria agregada a la lista. Cantidad: %d", memoria->cantidad_memoria);

    //avisamos al kernel_scheduler que se agregó una memoria nueva, para que pueda actualizar su información.
    t_paquete* paquete = crear_paquete(1, crear_buffer()); //Código de operación para nueva memoria agregada //Revisar
    agregar_a_paquete(paquete, cantidad_memoria, sizeof(int));
    enviar_paquete(paquete, socket_cliente_scheduler, logger);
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
    enviar_paquete(paquete, socket_cliente, logger);
    destruir_paquete(paquete);
}


agregar_instrucciones_a_diccionario(int pid, char* path_instrucciones, t_log* logger) {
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
            dictionary_put(diccionario_instrucciones, string_itoa(pid), programa);
            return;
        }
        list_add(programa->instrucciones, instruccion);
        programa->cantidad++;
    }
    // FIN CREADO POR IA, REVISAR-------------------------
    fclose(archivo);
    dictionary_put(diccionario_programas, string_itoa(pid), programa);
    log_info(logger, "Se agregaron %d instrucciones del proceso %d al diccionario", programa->cantidad, pid);
}