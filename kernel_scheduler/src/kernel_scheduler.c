
#include "kernel_scheduler.h"

t_log* logger; //global para que los planificadores lo puedan usar

char* algoritmo_planificacion;
char** algoritmos_cmn;
int rr_quantum;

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

//COLAS
t_queue* cola_new;
t_queue* cola_ready;
t_queue* cola_block;
t_queue* cola_exit;

t_pcb* proceso_Ejecutando; //guardamos el pcb del proceso que esta en exec

//Planificacion LARGO Y CORTO PLAZO
void planificador_largo_plazo(void){ //sin semaforos todavia
    while (!queue_is_empty(cola_new)) {
        t_pcb* pcb = queue_pop(cola_new);

        estadoProceso estado_anterior = pcb->estado;
        pcb->estado = READY;

        queue_push(cola_ready, pcb);

        log_info(logger, "## (%d) Pasa del estado %s al estado %s", pcb->pid, estado_a_string(estado_anterior), estado_a_string(pcb->estado));
    }

    planificador_corto_plazo();

}

void planificador_corto_plazo(void){
    if (queue_is_empty(cola_ready)) {
        return;
    }

    if (strcmp(algoritmo_planificacion, "FIFO") == 0) {
        planificar_FIFO(); //!!
    }
    else if (strcmp(algoritmo_planificacion, "RR") == 0) {
        planificar_RR();
    }
    else if (strcmp(algoritmo_planificacion, "CMN") == 0) {
        planificar_CMN();//prox checkpoint
    }
}


//Atender CPU y IO
void* atender_cpu(void* arg) {
    // TODO:
    return NULL;
}

void* atender_io(void* arg) {
    // TODO:
    return NULL;
}

int modulos_permitidos[] = {MODULE_CPU, MODULE_IO};

int main(int argc, char* argv[]) {

    if (argc < 3) {
        printf("Se espera: ./kernel_scheduler [Archivo Config] [Path Proceso Inicial]\n");
        return EXIT_FAILURE;
    }

    logger = log_create("kernel_scheduler.log","KERNEL",1,LOG_LEVEL_INFO);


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

    //para planificacion
    algoritmo_planificacion = config_get_string_value(config, "PLANIFICATION_ALGORITHM");
    algoritmos_cmn = config_get_array_value(config, "QUEUES_ALGORITHMS");
    rr_quantum = config_get_int_value(config, "RR_QUANTUM");



    log_info(logger,"Iniciando Kernel Scheduler...");

    // # Conexión a memoria #
    int conexion_memoria = crear_conexion(ip_memoria, puerto_memoria, logger);
    if(conexion_memoria == -1){
        log_error(logger,"No se pudo conectar a Kernel Memory");
        return EXIT_FAILURE;
    }

    log_info(logger,"## Conectado a Kernel Memory");

    handshake_cliente(MODULE_KERNEL_SCHEDULER, conexion_memoria, logger);
    //handshake_cliente(1, conexion_memoria, logger, "MEMORIA");


    //# Creacion colas #
    cola_new = queue_create();
    cola_ready = queue_create();
    cola_exit = queue_create();

    log_info(logger, "Colas inicializadas");


    //# Proceso inicial (PID 0) #
    char* path_inicial = argv[2];
    t_pcb* pcb_inicial = crear_pcb(path_inicial);

    log_info(logger, "## (%d) Se crea el proceso - Estado: NEW", pcb_inicial->pid);

    // agrego a new
    queue_push(cola_new, pcb_inicial); 
    planificador_largo_plazo(); //NEW -> READY 
    //Nota: Desp tendria que haber un hilo por planificador y usar semaforos


    //# Inicio servidor para CPU y IO #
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
