#include "io.h"

char* TIPO_IO;
int SOCKET_CONEXION_KERNEL_SCHEDULER;

t_log* logger;

int tipo_io();
void funcion_io_stdin();
void funcion_io_stdout();
void funcion_io_sleep();

int main(int argc, char* argv[]) {


    logger = log_create("io.log", "IO", true, LOG_LEVEL_INFO);

    if(argc < 3) {
        log_error(logger, "Falta archivo de configuración");
        return EXIT_FAILURE;
    }

    t_config* config = config_create(argv[1]);
    if(config == NULL)
    {
    log_error(logger, "No se pudo leer el archivo de configuración");
    return EXIT_FAILURE;
   }

    TIPO_IO= argv[2];// STDIN, STDOUT, SLEEP

    char* ip_kernel = config_get_string_value(config, "IP_KERNEL_SCHEDULER");
    char* puerto_kernel = config_get_string_value(config, "PUERTO_KERNEL_SCHEDULER");

    log_info(logger, "Iniciando IO...");

    // Conexión al scheduler (kernel)
    SOCKET_CONEXION_KERNEL_SCHEDULER = crear_conexion(ip_kernel, puerto_kernel, logger);

    if(SOCKET_CONEXION_KERNEL_SCHEDULER == -1) {
        log_error(logger, "No se pudo conectar a Kernel Scheduler");
        return EXIT_FAILURE;
    }

    log_info(logger, "## Conectado a Kernel Scheduler");

    if(!handshake_cliente(MODULE_IO, SOCKET_CONEXION_KERNEL_SCHEDULER, logger, "Kernel Scheduler")) {
        log_error(logger, "Handshake rechazado");
        return EXIT_FAILURE;
    }
    t_paquete* paquete = crear_paquete(OP_IO_KS_REGISTER, crear_buffer());
    agregar_a_paquete(paquete, TIPO_IO, strlen(TIPO_IO) + 1);
    enviar_paquete(paquete, SOCKET_CONEXION_KERNEL_SCHEDULER);
    destruir_paquete(paquete);

    switch (tipo_io()) {
        case TIPO_IO_STDIN:
            funcion_io_stdin();
            break;
        case TIPO_IO_STDOUT:
            funcion_io_stdout();
            break;
        case TIPO_IO_SLEEP:
            log_info(logger, "Iniciando IO SLEEP...");
            funcion_io_sleep();
            break;
        default:
            log_error(logger, "Tipo de IO desconocido");
            return EXIT_FAILURE;
    }


    liberar_conexion(SOCKET_CONEXION_KERNEL_SCHEDULER);
    log_destroy(logger);
    config_destroy(config);

    return EXIT_SUCCESS;
}

int tipo_io() {
    if(strcmp(TIPO_IO, "STDIN") == 0) {
        return TIPO_IO_STDIN;
    } else if(strcmp(TIPO_IO, "STDOUT") == 0) {
        return TIPO_IO_STDOUT;
    } else if(strcmp(TIPO_IO, "SLEEP") == 0) {
        return TIPO_IO_SLEEP;
    } else {
        return -1; // Tipo desconocido
    }
}

void funcion_io_stdin() {

    while (1) {
        int cod_op = recibir_cod_op(SOCKET_CONEXION_KERNEL_SCHEDULER);

        if (cod_op <= 0) { // Recibe la operación del cliente
            log_error(logger, "El servidor (KERNEL SCHEDULER) fue cerrado o ha ocurrido un error al recibir la operación.");
            close(SOCKET_CONEXION_KERNEL_SCHEDULER);
            return;
        }

        if (cod_op == OP_KS_IO_STDIN) {

            t_list* paquete = recibir_paquete(SOCKET_CONEXION_KERNEL_SCHEDULER);
            int pid = *(int*)list_get(paquete, 0);
            int N = *(int*)list_get(paquete, 1);
            
            log_info(logger, "## PID: %d - Inicio de IO", pid);

            // buffer temporal (grande, inicializado en 0)
            char input[1024] = {0};

            log_info(logger, "## PID: %d - Ingrese <%d> caracteres:", pid, N);//## PID: <PID> - Ingrese <CANTIDAD A LEER> caracteres:
            
           
            if (fgets(input, sizeof(input), stdin) == NULL) {
            log_error(logger, "Error leyendo stdin");
            list_destroy_and_destroy_elements(paquete, free);
            continue;
            }


            // eliminar '\n' si existe
            input[strcspn(input, "\n")] = '\0';

            // buffer final EXACTO de N bytes (relleno con \0)
            void* buffer = calloc(1, N);
            if (buffer == NULL) {
                log_error(logger, "Error reservando memoria");
                list_destroy_and_destroy_elements(paquete, free);
                continue;
            }

            // copiar truncando si es necesario
            size_t len = strlen(input);
            size_t bytes_a_copiar = (len < N) ? len : N;
            memcpy(buffer, input, bytes_a_copiar);

            // armar respuesta
            t_paquete* resp = crear_paquete(OP_IO_KS_STDIN_RESP, crear_buffer());
            agregar_a_paquete(resp, &pid, sizeof(int));
            agregar_a_paquete(resp, buffer, N);  // SIEMPRE N bytes
            enviar_paquete(resp, SOCKET_CONEXION_KERNEL_SCHEDULER);

            free(buffer);
            destruir_paquete(resp);
            list_destroy_and_destroy_elements(paquete, free);

            log_info(logger, "## PID: %d - Fin de IO", pid);
        }
        else {
            log_error(logger, "Código de operación desconocido: %d", cod_op);
        }
    }
}

void funcion_io_stdout() {

    while (1) {
        int cod_op = recibir_cod_op(SOCKET_CONEXION_KERNEL_SCHEDULER);

        if (cod_op <= 0) { // Recibe la operación del cliente
            log_error(logger, "El servidor (KERNEL SCHEDULER) fue cerrado o ha ocurrido un error al recibir la operación.");
            close(SOCKET_CONEXION_KERNEL_SCHEDULER);
          
            return;
        }

        if (cod_op == OP_KS_IO_STDOUT) {

            t_list* list_paquete = recibir_paquete(SOCKET_CONEXION_KERNEL_SCHEDULER);
            int pid = *(int*) list_get(list_paquete, 0);
            void* buffer = list_get(list_paquete, 1);
            int size=*(int*)list_get(list_paquete,2);
            
            log_info(logger, "## PID: %d - Inicio de IO", pid);

            // imprimir por pantalla (binario seguro)
            fwrite(buffer, 1, size, stdout);
            printf("\n");

            // para log → lo convertimos a string segura
            char* str = malloc(size + 1);
            memcpy(str, buffer, size);
            str[size] = '\0';

            log_info(logger, "## PID: <%d> - Contenido <%s>", pid, str); //## PID: <PID> - <CONTENIDO A IMPRIMIR>

            free(str);

            // avisar al kernel que terminó
            t_paquete* respuesta = crear_paquete(OP_IO_KS_STDOUT_DONE, crear_buffer());
            agregar_a_paquete(respuesta, &pid, sizeof(int));
            enviar_paquete(respuesta, SOCKET_CONEXION_KERNEL_SCHEDULER);
            destruir_paquete(respuesta);
            
            list_destroy_and_destroy_elements(list_paquete, free); // liberar la lista y sus elementos

            log_info(logger, "## PID: %d - Fin de IO", pid);
        }
        else {
            log_error(logger, "Código de operación desconocido: %d", cod_op);
        }
    }
}

void funcion_io_sleep() {

    while (1) {
        int cod_op = recibir_cod_op(SOCKET_CONEXION_KERNEL_SCHEDULER);

        if (cod_op <= 0) { // Recibe la operación del cliente
            log_error(logger, "El servidor (KERNEL SCHEDULER) fue cerrado o ha ocurrido un error al recibir la operación.");
            close(SOCKET_CONEXION_KERNEL_SCHEDULER);
          
            return;
        }

        if (cod_op == OP_KS_IO_SLEEP) {

            t_list* list_paquete = recibir_paquete(SOCKET_CONEXION_KERNEL_SCHEDULER);

            int pid = *(int*) list_get(list_paquete, 0);
            int tiempo = *(int*) list_get(list_paquete, 1);
            

            log_info(logger, "## PID: %d - Inicio de IO", pid);
            log_info(logger, "## PID: %d - Haciendo sleep por %d milisegundos.", pid, tiempo);

            //sleep(tiempo);
            usleep(tiempo * 1000);

            // avisar al kernel que terminó
            t_paquete* paquete= crear_paquete(OP_IO_KS_SLEEP_DONE,crear_buffer());
            agregar_a_paquete(paquete,&pid,sizeof(int));
            enviar_paquete(paquete,SOCKET_CONEXION_KERNEL_SCHEDULER);

            log_info(logger, "## PID: %d - Fin de IO", pid);

            list_destroy_and_destroy_elements(list_paquete,free);
            destruir_paquete(paquete);
        }
        else {
            log_error(logger, "Código de operación desconocido: %d", cod_op);
        }
    }
}