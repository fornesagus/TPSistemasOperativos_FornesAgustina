
#include "kernel_scheduler.h"

static int contador_pid = 0;

int generar_pid() {
    return contador_pid++;
}

t_pcb* crear_pcb(char* path) {
    t_pcb* pcb = malloc(sizeof(t_pcb));

    pcb->pid = generar_pid();
    pcb->pc = 0;
    pcb->estado = NEW;
    pcb->path = strdup(path); // Duplicamos el string para que tenga su propia memoria
    return pcb;
}

t_queue* cola_new;
t_queue* cola_ready;
t_queue* cola_exit;

void* atender_cpu(void* arg) {
    // TODO
    return NULL;
}

void* atender_io(void* arg) {
    // TODO
    return NULL;
}

int modulos_permitidos[] = {MODULE_CPU, MODULE_IO};

int main(int argc, char* argv[]) {

    if (argc < 3) {
        printf("Se espera: ./kernel_scheduler [Archivo Config] [Path Proceso Inicial]\n");
        return EXIT_FAILURE;
    }

    t_log* logger = log_create("kernel_scheduler.log","KERNEL",1,LOG_LEVEL_INFO);


    //lectura del .config
    t_config* config = config_create(argv[1]);
   
    if (config == NULL) {
        log_error(logger, "No se pudo leer el archivo de configuración");
        log_destroy(logger);
        return EXIT_FAILURE;
    }

    char* ip_memoria = config_get_string_value(config,"IP_MEMORIA");
    char* puerto_memoria = config_get_string_value(config,"PUERTO_MEMORIA");
    char* puerto_kernel = config_get_string_value(config,"PUERTO_ESCUCHA");


    log_info(logger,"Iniciando Kernel Scheduler...");

    // #### conexión a memoria ####
    int conexion_memoria = crear_conexion(ip_memoria, puerto_memoria, logger);
    if(conexion_memoria == -1){
        log_error(logger,"No se pudo conectar a Kernel Memory");
        return EXIT_FAILURE;
    }

    log_info(logger,"## Conectado a Kernel Memory");

    handshake_cliente(MODULE_KERNEL_SCHEDULER, conexion_memoria, logger);
    //handshake_cliente(1, conexion_memoria, logger, "MEMORIA");


    //### Creacion colas ###
    cola_new = queue_create();
    cola_ready = queue_create();
    cola_exit = queue_create();

    log_info(logger, "Colas inicializadas");


    //### Proceso inicial (PID 0) ###
    char* path_inicial = argv[2];
    t_pcb* pcb_inicial = crear_pcb(path_inicial);

    log_info(logger, "## (%d) Se crea el proceso - Estado: NEW", pcb_inicial->pid);

    // agrego a new
    queue_push(cola_new, pcb_inicial); 
    // Nota: Tendria que haber un hilo por planificador y usar mutex creo



    //#### Inicio servidor para CPU y IO 
    // TODO: hacerlo multihilo
    int servidor = iniciar_servidor(logger,"KERNEL SCHEDULER", NULL, puerto_kernel);
    log_info(logger,"Kernel Scheduler escuchando..."); 

    while (1) {
        int socket_cliente = esperar_cliente(servidor, logger);
        if (socket_cliente < 0) {
            log_error(logger, "Error aceptando conexión entrante");
            continue;
        }

        int* socket_cliente_hilo = malloc(sizeof(int)); // Pedimos memoria para "guardar" el socket, para poder usar el pthread_create
        *socket_cliente_hilo = socket_cliente;          

        int tipo_modulo = handshake_servidor(
            socket_cliente,
            logger,
            modulos_permitidos,
            sizeof(modulos_permitidos) / sizeof(int)
        );

        if (tipo_modulo == -1) {
            log_error(logger, "Handshake fallido con cliente entrante, modulo no permitido");
            close(socket_cliente);
            continue;
        }

        pthread_t hilo_cliente; //multihilo

        switch (tipo_modulo) {
            case MODULE_CPU:
                log_info(logger, "## CPU conectada correctamente"); 

                pthread_create(&hilo_cliente, NULL, atender_cpu, socket_cliente_hilo);
                pthread_detach(hilo_cliente);
                // Cuando sean varios el log obligatorio es ## CPU <ID CPU> Conectada
                // Desp desde acá se atenderia la CPU
                break;

            case MODULE_IO:
                log_info(logger, "## IO conectada correctamente");
                pthread_create(&hilo_cliente, NULL, atender_io, socket_cliente_hilo);
                pthread_detach(hilo_cliente);
                // Desp desde acá se atenderia la I/O
                break;

            default:
                log_error(logger, "Modulo desconocido");
                close(socket_cliente);
                break;
        }
    }

    terminar_programa(conexion_memoria, logger, config);
    return EXIT_SUCCESS;
}
