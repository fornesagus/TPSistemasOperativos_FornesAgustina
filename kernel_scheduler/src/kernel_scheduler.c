
#include "kernel_scheduler.h"
#include "conexiones_modulos.h"
#include "mutex_KS.h"
#include "conexion.h"
#include "planificacion.h"
t_log *logger;

t_algoritmo_planificacion algoritmo_planificacion;
int rr_quantum;//en ms
int suspension_timeout;//en ms
int conexion_memoria;
bool queue_preemption;
int cpus_libres=0;
int contador_pid = 0;
int contador_cpu = 0;

t_dictionary* pcb_table;
pthread_mutex_t mutex_pcb_table; 

t_list* lista_colas_ready; //dentro tiene t_list_ready
t_list *cpus_conectadas;
t_list *ios_conectadas;
t_list *lista_mutex;
t_list* lista_procesos_susp; //simularemos cola ordenada segun pid y timepo de suispendido.

// COLAS

t_queue_io* cola_pedidos_io_sleep;
t_queue_io* cola_pedidos_io_stdin;
t_queue_io* cola_pedidos_io_stdout;

t_queue *cola_new;
t_queue* cola_ready;
t_queue *cola_block;
t_queue *cola_exit;

// MUTEX
pthread_mutex_t mutex_mutexes; //proteger lista  mutexs_ficticios.

pthread_mutex_t mutex_new;//proteger cola new.
pthread_mutex_t mutex_ready;//proteger cola ready.
pthread_mutex_t mutex_block;//proteger cola block.
pthread_mutex_t mutex_exec;//revisar. preguntar para que es.
pthread_mutex_t mutex_exit; //para proteger cola de exits.

//para proteger cola de exits.

pthread_mutex_t mutex_lista_cpu; // para protejer la lista de cpus_conectadas.
pthread_mutex_t mutex_lista_io;//proteger lista de ios.
pthread_mutex_t mutex_procesos_susp; //proteger lista g_procesos_susp_block;

//pthread_mutex_t mutex_dispatch; // necesario para que durante pedido de compactacion los dispatch no ocurran. 
pthread_mutex_t mutex_st_scheduler;//para deshabilitar st_scheduler durante compactacion.
//pthread_mutex_t mutex_enviar_compact_ready;//para avisar a manejar_compactacion() que pude enviar el mensaje a KM.
pthread_cond_t cond_cola_block;

// SEMAFOROS - contador
sem_t sem_procesos_new;
sem_t sem_procesos_ready;
sem_t sem_procesos_block;

sem_t sem_cpus_libres;
sem_t sem_cpus_desalojadas;

sem_t sem_io_libres_sleep;
sem_t sem_io_libres_stdin;
sem_t sem_io_libres_stdout;

sem_t sem_pedidos_io_sleep;
sem_t sem_pedidos_io_stdin;
sem_t sem_pedidos_io_stdout;

sem_t sem_pedidos_syscalls;
sem_t sem_pedidos_replanificar_st;
//sem_t sem_pedidos_replanificar_mt;

// ======== MAIN ========
int modulos_permitidos[] = {
    MODULE_CPU, 
    MODULE_IO
};

int main(int argc, char *argv[])
{

    if (argc < 3)
    {
        printf("Se espera: ./kernel_scheduler [Archivo Config] [Path Proceso Inicial]\n");
        return EXIT_FAILURE;
    }

    logger = log_create("kernel_scheduler.log", "KERNEL", 1, LOG_LEVEL_INFO);

    // lectura del .config
    t_config *config = config_create(argv[1]);

    if (config == NULL)
    {
        log_error(logger, "No se pudo leer el archivo de configuración");
        log_destroy(logger);
        return EXIT_FAILURE;
    }

    char *ip_memoria = config_get_string_value(config, "IP_KERNEL_MEMORY");
    char *puerto_memoria = config_get_string_value(config, "PUERTO_KERNEL_MEMORY");
    char *puerto_kernel = config_get_string_value(config, "PUERTO_ESCUCHA");

    // para planificacion
    algoritmo_planificacion = string_a_algoritmo(config_get_string_value(config, "PLANIFICATION_ALGORITHM"));
    char** algoritmos_cmn = NULL;

    //inicializar_colas_ready() solo recorre algoritmos_cmn dentro del caso CMN. Para RR, crea una única cola RR y no usa ese puntero.
    if (algoritmo_planificacion == CMN) { 
        if (!config_has_property(config, "QUEUES_ALGORITHMS")) {
            log_error(logger, "Falta QUEUES_ALGORITHMS para planificación CMN");
            config_destroy(config);
            log_destroy(logger);
            return EXIT_FAILURE;
        }

        algoritmos_cmn = config_get_array_value(config, "QUEUES_ALGORITHMS");
    }

    suspension_timeout= config_get_int_value(config,"SUSPENSION_TIMEOUT");
    rr_quantum = config_get_int_value(config, "RR_QUANTUM");
    queue_preemption = strcmp(config_get_string_value(config, "QUEUE_PREEMPTION"), "TRUE") == 0;
    
    

    log_info(logger, "Iniciando Kernel Scheduler...");

    // # Conexión a memoria #
    conexion_memoria = crear_conexion(ip_memoria, puerto_memoria, logger);
    if (conexion_memoria == -1)
    {
        log_error(logger, "No se pudo conectar a Kernel Memory");
        return EXIT_FAILURE;
    }
    //log_obligarotorio_1
    log_info(logger, "## Conectado a Kernel Memory");

    handshake_cliente(MODULE_KERNEL_SCHEDULER, conexion_memoria, logger, "KERNEL MEMORIA");

    //PRIMERO CREAMOS ESTRUCTURAS
    // #Creacion de diccionarios
    pcb_table=dictionary_create();

    // # Creacion colas #
    cola_new = queue_create();
    //cola_ready = queue_create(); //se maneja por lista ya que necesitamos poder buscar en esta para desalojo.
    cola_block = queue_create();
    cola_exit = queue_create();

    cola_pedidos_io_sleep = malloc(sizeof(t_queue_io));
    cola_pedidos_io_sleep->queue = queue_create();
    cola_pedidos_io_sleep->tipo_io = IO_SLEEP;
    pthread_mutex_init(& cola_pedidos_io_sleep->mutex, NULL);
    
     cola_pedidos_io_stdin = malloc(sizeof(t_queue_io));
    cola_pedidos_io_stdin->queue = queue_create();
    cola_pedidos_io_stdin->tipo_io = IO_STDIN;
    pthread_mutex_init(& cola_pedidos_io_stdin->mutex, NULL);
    
    cola_pedidos_io_stdout = malloc(sizeof(t_queue_io));
    cola_pedidos_io_stdout->queue = queue_create();
    cola_pedidos_io_stdout->tipo_io = IO_STDOUT;
    pthread_mutex_init(& cola_pedidos_io_stdout->mutex, NULL);
    log_info(logger, "Colas inicializadas");

    //Listas
    cpus_conectadas = list_create();
    ios_conectadas = list_create();
    lista_mutex = list_create();
    lista_procesos_susp=list_create();
    inicializar_colas_ready(algoritmos_cmn);
    log_info(logger, "Colas inicializadas");
    // # Mutex #  
    pthread_mutex_init(&mutex_mutexes, NULL);

    pthread_mutex_init(&mutex_new, NULL);
    pthread_mutex_init(&mutex_ready, NULL);
    pthread_mutex_init(&mutex_block, NULL);
    pthread_mutex_init(&mutex_exec, NULL);
    pthread_mutex_init(&mutex_exit, NULL);

    pthread_mutex_init(&mutex_lista_cpu, NULL);
    pthread_mutex_init(&mutex_lista_io, NULL);
    pthread_mutex_init(&mutex_procesos_susp, NULL);
    pthread_mutex_init(&mutex_st_scheduler, NULL);
    pthread_mutex_init(&mutex_pcb_table, NULL);

    pthread_condattr_t cond_attr;
    pthread_condattr_init(&cond_attr);
    pthread_condattr_setclock(&cond_attr, CLOCK_MONOTONIC);
    pthread_cond_init(&cond_cola_block, &cond_attr);
    pthread_condattr_destroy(&cond_attr);


    log_info(logger, "Mutexs inicializados");

    // # Semáforos #
    sem_init(&sem_procesos_new, 0, 0);
    sem_init(&sem_procesos_ready, 0, 0);
    sem_init (&sem_procesos_block,0,0);

    sem_init(&sem_cpus_libres, 0, 0);
    sem_init(&sem_cpus_desalojadas, 0, 0);
    sem_init(&sem_pedidos_replanificar_st, 0, 0); //Sem que activa al planificador de corto plazo

    sem_init(&sem_io_libres_sleep,0,0) ;
    sem_init(&sem_io_libres_stdin,0,0) ;
    sem_init(&sem_io_libres_stdout,0,0) ;

    sem_init(&sem_pedidos_io_sleep,0,0) ;
    sem_init(&sem_pedidos_io_stdin,0,0) ;
    sem_init(&sem_pedidos_io_stdout,0,0) ;

    sem_init(&sem_pedidos_syscalls,0,0) ;
    log_info(logger, "Semaforos inicializados");

    // # Proceso inicial (PID 0) #
    char *path_inicial = argv[2];
    t_pcb *pcb_inicial = crear_pcb(path_inicial, 0);
    register_pcb(pcb_inicial);

    //LUEGO EL HILO, por que sino genera race condition
    pthread_t hilo_atender_kernel_memory;
    pthread_create(&hilo_atender_kernel_memory, NULL, atender_kernel_memory, &conexion_memoria);
    pthread_detach(hilo_atender_kernel_memory);


    log_info(logger, "## (%d) Se crea el proceso - Estado: NEW", pcb_inicial->pid);

    avisar_creacion_proceso_a_memoria(pcb_inicial);

    // Agrego a new
    pthread_mutex_lock(&mutex_new);
    queue_push(cola_new, pcb_inicial);
    pthread_mutex_unlock(&mutex_new);

    // Aviso que hay un proceso en NEW, para el planificador a largo plazo
    sem_post(&sem_procesos_new);

    // # Hilos de planificación #
    pthread_t hilo_largo_plazo;
    pthread_create(&hilo_largo_plazo, NULL, planificador_largo_plazo, NULL);
    pthread_detach(hilo_largo_plazo);

    pthread_t hilo_mediano_plazo;
    pthread_create(&hilo_mediano_plazo, NULL, planificador_mediano_plazo, NULL);
    pthread_detach(hilo_mediano_plazo);

    pthread_t hilo_corto_plazo;
    pthread_create(&hilo_corto_plazo, NULL, planificador_corto_plazo, NULL);
    pthread_detach(hilo_corto_plazo);

    // Hilos de atender
    pthread_t hilo_pedidos_io_sleep;
    pthread_create(&hilo_pedidos_io_sleep, NULL, atender_pedidos_io_sleep , NULL);
    pthread_detach(hilo_pedidos_io_sleep);

    pthread_t hilo_pedidos_io_stdin;
    pthread_create(&hilo_pedidos_io_stdin, NULL, atender_pedidos_io_stdin , NULL);
    pthread_detach(hilo_pedidos_io_stdin);

    pthread_t hilo_pedidos_io_stdout;
    pthread_create(&hilo_pedidos_io_stdout, NULL, atender_pedidos_io_stdout , NULL);
    pthread_detach(hilo_pedidos_io_stdout);

    // # Inicio servidor para CPU y IO #
    int servidor = iniciar_servidor(logger, "KERNEL SCHEDULER", NULL, puerto_kernel);
    log_info(logger, "Kernel Scheduler escuchando...");

    while (1)
    {
        int socket_cliente = esperar_cliente(servidor, logger);
        if (socket_cliente < 0)
        {
            log_error(logger, "Error aceptando conexión entrante");
            continue;
        }

        int *socket_cliente_hilo = malloc(sizeof(int)); // Pedimos memoria para "guardar" el socket, para poder usar el pthread_create
        *socket_cliente_hilo = socket_cliente;

        int tipo_modulo = handshake_servidor(
            socket_cliente,
            logger,
            modulos_permitidos,
            sizeof(modulos_permitidos) / sizeof(int));

        if (tipo_modulo == -1)
        {
            log_error(logger, "Handshake fallido con cliente entrante, modulo no permitido");
            close(socket_cliente);
            continue;
        }

        pthread_t hilo_cliente; // multihilo

        switch (tipo_modulo)
        {
        case MODULE_CPU:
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