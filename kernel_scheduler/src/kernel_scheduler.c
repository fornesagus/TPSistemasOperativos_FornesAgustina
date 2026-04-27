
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


int modulos_permitidos[] = {MODULE_CPU, MODULE_IO};

int main(int argc, char* argv[]) {

    //Para tener de referencia que ingresar al principio cuando se haga lo del patn
    
    if (argc < 3) {
        printf("Seespera: ./kernel_scheduler [Archivo Config] [Path Proceso Inicial]\n");
        return EXIT_FAILURE;
    }
    //creacion logger
    t_log* logger = log_create("kernel_scheduler.log","KERNEL",1,LOG_LEVEL_INFO);

    //creacion colas
    cola_new = queue_create();
    cola_ready = queue_create();
    cola_exit = queue_create();

    log_info(logger, "Colas inicializadas");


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



    log_info(logger,"Iniciando Kernel Scheduler");

    // conexión a memoria
    int conexion_memoria = crear_conexion(ip_memoria, puerto_memoria, logger);
    if(conexion_memoria == -1){
        log_error(logger,"No se pudo conectar a Kernel Memory");
        return EXIT_FAILURE;
    }

    log_info(logger,"## Conectado a Kernel Memory");

    handshake_cliente(MODULE_KERNEL_SCHEDULER, conexion_memoria, logger);
    
    //handshake_cliente(1, conexion_memoria, logger, "MEMORIA");

    //Inicio servidor para CPU y IO
    int servidor = iniciar_servidor(logger,"KERNEL SCHEDULER", NULL, puerto_kernel);

    log_info(logger,"Kernel Scheduler escuchando"); //ya que pueden conectarse CPUs y i/o
    
    while (1) {
        int socket_cliente = esperar_cliente(servidor, logger);

        if (socket_cliente < 0) {
            log_error(logger, "Error aceptando conexión entrante");
            continue;
        }

        int tipo_modulo = handshake_servidor(
            socket_cliente,
            logger,
            modulos_permitidos,
            sizeof(modulos_permitidos) / sizeof(int)
        );

        if (tipo_modulo == -1) {
            log_error(logger, "Handshake fallido con cliente entrante");
            close(socket_cliente);
            continue;
        }

        switch (tipo_modulo) {
            case MODULE_CPU:
                log_info(logger, "## CPU conectada correctamente"); 
                // Cuando sean varios el log obligatorio es ## CPU <ID CPU> Conectada
                // Desp desde acá se atenderia la CPU
                break;

            case MODULE_IO:
                log_info(logger, "## IO conectada correctamente");
                // Desp desde acá se atenderia la I/O
                break;

            default:
                log_error(logger, "Módulo no esperado luego del handshake");
                close(socket_cliente);
                break;
        }
    }


    // Proceso inicial (PID 0)
    char* path_inicial = argv[2];
    t_pcb* pcb_inicial = crear_pcb(path_inicial);

    //log obligatorio
    log_info(logger, "## (%d) Se crea el proceso - Estado: NEW", pcb_inicial->pid);

    // agrego a new
    queue_push(cola_new, pcb_inicial); // Nota: Cuando haya hilos usamos mutex creo

   


    terminar_programa(conexion_memoria, logger, config);
    return EXIT_SUCCESS;
}
