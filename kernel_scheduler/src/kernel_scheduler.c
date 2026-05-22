
#include "kernel_scheduler.h"
#include <stdbool.h>

t_log* logger; //global para que los planificadores lo puedan usar

char* algoritmo_planificacion;
char** algoritmos_cmn;
int rr_quantum;

static int contador_pid = 0;
static int contador_cpu = 0;
t_list* cpus_conectadas;

//COLAS
t_queue* cola_new;
t_queue* cola_ready;
t_queue* cola_block;
t_queue* cola_exit;

//MUTEX
pthread_mutex_t mutex_new;
pthread_mutex_t mutex_ready;
pthread_mutex_t mutex_block;
pthread_mutex_t mutex_exec;
pthread_mutex_t mutex_cpus; //para protejer la lista de cpus_conectadas
pthread_mutex_t mutex_exit;

// SEMAFOROS - contador
sem_t sem_procesos_new;
sem_t sem_procesos_ready;
sem_t sem_cpus_libres;

int generar_pid() {
    return contador_pid++;
}

t_pcb* crear_pcb(char* path, int prioridad) {
    t_pcb* pcb = malloc(sizeof(t_pcb));

    pcb->pid = generar_pid();
    pcb->pc = 0;
    pcb->prioridad = prioridad;
    pcb->estado = NEW;
    pcb->path = strdup(path); // Duplicamos el string para que tenga su propia memoria
    return pcb;
}

char* estado_a_string(estadoProceso estado) {
    switch (estado) {
        case NEW: return "NEW";
        case READY: return "READY";
        case EXEC: return "EXEC";
        case BLOCK: return "BLOCK";
        case SUSP_READY: return "SUSP. READY";
        case SUSP_BLOCK: return "SUSP. BLOCK";
        case EXIT: return "EXIT";
        default: return "UNKNOWN";
    }
}


t_cpu* obtener_cpu_libre() {
    pthread_mutex_lock(&mutex_cpus);

    for (int i = 0; i < list_size(cpus_conectadas); i++) {
        t_cpu* cpu = list_get(cpus_conectadas, i);

        if (cpu->libre) {
            cpu->libre = false;
            pthread_mutex_unlock(&mutex_cpus);
            return cpu;
        }
    }

    pthread_mutex_unlock(&mutex_cpus);
    return NULL;
}


//Planificacion LARGO Y CORTO PLAZO
void* planificador_largo_plazo(void* arg){ 
    while (1) {
        sem_wait(&sem_procesos_new); //cuando hay algo en la cola new "se despierta"

        pthread_mutex_lock(&mutex_new);
        t_pcb* pcb = queue_pop(cola_new);
        pthread_mutex_unlock(&mutex_new);

        cambiar_estado(pcb, READY);

        pthread_mutex_lock(&mutex_ready);
        queue_push(cola_ready, pcb); 
        pthread_mutex_unlock(&mutex_ready);

        sem_post(&sem_procesos_ready); //para el de corto plazo
    }

    return NULL;

}

void* planificador_corto_plazo(void* arg){
    while (1) {
        sem_wait(&sem_cpus_libres);
        sem_wait(&sem_procesos_ready); // Espera que una CPU esté disponible

        pthread_mutex_lock(&mutex_ready);
        t_pcb* pcb = queue_pop(cola_ready);
        pthread_mutex_unlock(&mutex_ready);

        t_cpu* cpu = obtener_cpu_libre();

        if (cpu == NULL) {
            log_error(logger, "No se encontró CPU libre aunque sem_cpus_libres indicó disponibilidad");

            pthread_mutex_lock(&mutex_ready);
            queue_push(cola_ready, pcb);
            pthread_mutex_unlock(&mutex_ready);

            sem_post(&sem_procesos_ready);
            sem_post(&sem_cpus_libres);
            continue;
        }

        cambiar_estado(pcb, EXEC);

        cpu->pcb_ejecutando = pcb;

        enviar_dispatch_a_cpu(cpu, pcb);  

        if (strcmp(algoritmo_planificacion, "RR") == 0) {
            pthread_t t_quantum;
            pthread_create(&t_quantum, NULL, reloj_quantum, cpu); // le paso cpu pq necesita saber el socket_interrupt y pcb que esta ejecutando
            pthread_detach(t_quantum);
        }

    }  

    return NULL; 
}

void* reloj_quantum(void* arg){
    t_cpu* cpu = (t_cpu*) arg;

    usleep(rr_quantum * 1000);

    pthread_mutex_lock(&mutex_cpus);

    t_pcb* pcb = cpu->pcb_ejecutando;

    if (pcb == NULL) {
        log_debug(logger, "RR: venció quantum en CPU %d, pero la CPU ya no tiene PCB ejecutando", cpu->id_cpu);
        pthread_mutex_unlock(&mutex_cpus);
        return NULL;
    }

    if (pcb->estado != EXEC) {
        log_debug(logger, "RR: venció quantum para PID %d, pero ya no está en EXEC", pcb->pid);
        pthread_mutex_unlock(&mutex_cpus);
        return NULL;
    }

    if (pcb != NULL && pcb->estado == EXEC) {
        log_info(logger, "## (%d) - Desalojado por fin de quantum", pcb->pid);

        //Enviar interrupción a CPU
        interrumpir_cpu_por_quantum(cpu, pcb->pid);
    }

    pthread_mutex_unlock(&mutex_cpus);
    return NULL;
}

void cambiar_estado(t_pcb* pcb, estadoProceso nuevo_estado) {
    estadoProceso anterior = pcb->estado;
    pcb->estado = nuevo_estado;

    log_info(logger,
        "## (%d) Pasa del estado %s al estado %s",
        pcb->pid,
        estado_a_string(anterior),
        estado_a_string(nuevo_estado)
    );
}

void interrumpir_cpu_por_quantum(t_cpu* cpu, int pid) {
    t_paquete* paquete = crear_paquete(OP_KS_CPU_INTERRUPT_CLOCK, crear_buffer());

    agregar_a_paquete(paquete, &pid, sizeof(int));

    enviar_paquete(paquete, cpu->socket_interrupt);
    destruir_paquete(paquete);
}
/*

void manejar_quantum_done(t_cpu* cpu) {}
*/

void manejar_exit(t_cpu* cpu) {
    t_pcb* pcb = cpu->pcb_ejecutando;

    if(pcb == NULL){
        log_error(logger, "CPU %d aviso EXIT pero no tenia PCB ejecutando", cpu->id_cpu);
        return;
    }

    log_info(logger, "## (%d) - Solicito syscall: EXIT", pcb->pid);

    cambiar_estado(pcb, EXIT);

    pthread_mutex_lock(&mutex_exit);
    queue_push(cola_exit, pcb);
    pthread_mutex_unlock(&mutex_exit);

    log_info(logger, "##(%d) Finalizo su ejecucion con motivo de SUCESS", pcb->pid);

    liberar_cpu(cpu);
}

void manejar_quantum_completo(t_cpu* cpu) {
    t_pcb* pcb = cpu->pcb_ejecutando;

    if(pcb == NULL){
        log_error(logger, "CPU %d aviso fin de Quantum pero no tenia PCB ejecutando", cpu->id_cpu);
        return;
    }
    
    log_info(logger, "## (%d) - Desalojado por fin de quantum", pcb->pid);

    cambiar_estado(pcb, READY);

    pthread_mutex_lock(&mutex_ready);
    queue_push(cola_ready, pcb);
    pthread_mutex_unlock(&mutex_ready);

    liberar_cpu(cpu);

    sem_post(&sem_procesos_ready);
}

void manejar_io_desde_cpu(t_cpu* cpu){
    t_pcb* pcb = cpu->pcb_ejecutando;

    if(pcb == NULL){
        log_error(logger, "CPU %d pidio IO pero no tenia PCB ejecutando", cpu->id_cpu);
        return;
    }   

    log_info(logger, "## (%d) - Solicito syscall: IO", pcb->pid);

    cambiar_estado(pcb, BLOCK);

    pthread_mutex_lock(&mutex_block);
    queue_push(cola_block, pcb);
    pthread_mutex_unlock(&mutex_block);

    liberar_cpu(cpu);
}


void enviar_dispatch_a_cpu(t_cpu* cpu, t_pcb* pcb) {
    t_paquete* paquete = crear_paquete(OP_KS_CPU_DISPATCH, crear_buffer());

    agregar_a_paquete(paquete, &(pcb->pid), sizeof(int));
    agregar_a_paquete(paquete, &(pcb->pc), sizeof(int));

    enviar_paquete(paquete, cpu->socket_dispatch);
    destruir_paquete(paquete);
}

void liberar_cpu(t_cpu* cpu) { //Cuando este ejecutando y vaya a EXIT, BLOCK o corte por quantum
    pthread_mutex_lock(&mutex_cpus);

    cpu->libre = true;
    cpu->pcb_ejecutando = NULL;

    pthread_mutex_unlock(&mutex_cpus);

    sem_post(&sem_cpus_libres);
}

//Atender CPU y IO
void* atender_cpu(void* arg) {
    int socket_cpu = *(int*) arg;
    free(arg);

    t_cpu* cpu = malloc(sizeof(t_cpu));

    cpu->id_cpu = contador_cpu++;
    cpu->socket_dispatch = socket_cpu;
    cpu->socket_interrupt = socket_cpu;
    cpu->libre = true;
    cpu->pcb_ejecutando = NULL;

    pthread_mutex_lock(&mutex_cpus);
    list_add(cpus_conectadas, cpu);
    pthread_mutex_unlock(&mutex_cpus);

    log_info(logger, "## CPU %d Conectada", cpu->id_cpu);

    sem_post(&sem_cpus_libres);

    while(1){
        int cod_op = recibir_cod_op(socket_cpu);

        if(cod_op == -1){
            log_info(logger, "CPU %d Desconectada", cpu->id_cpu);
            break;
        }
        // Poner respuestas de CPU
        //Syscall, fin de proceso, bloquero por IO, etc
        switch (cod_op) {
            case OP_CPU_KS_EXIT:
                manejar_exit(cpu);
                break;

            case OP_CPU_KS_IO:
                manejar_io_desde_cpu(cpu);
                break;

            case OP_CPU_KS_INIT_PROC:
                manejar_init_proc(cpu);
                break;

            case OP_CPU_KS_QUANTUM:
                manejar_quantum_completo(cpu);
                break;

            case OP_CPU_KS_MUTEX_CREATE:
                //manejar_mutex_create(cpu);
                break;

            case OP_CPU_KS_MUTEX_LOCK:
                //manejar_mutex_lock(cpu);
                break;

            case OP_CPU_KS_MUTEX_UNLOCK:
                //manejar_mutex_unlock(cpu);
                break;

            default:
                log_error(logger, "Opcode no reconocido desde CPU: %d", cod_op);
                break;
        }
    }

    close(socket_cpu);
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

    handshake_cliente(MODULE_KERNEL_SCHEDULER, conexion_memoria, logger, "KERNEL MEMORIA");
    //handshake_cliente(1, conexion_memoria, logger, "MEMORIA");


    //# Creacion colas #
    cola_new = queue_create();
    cola_ready = queue_create();
    cola_block = queue_create();
    cola_exit = queue_create();

    cpus_conectadas = list_create();

    log_info(logger, "Colas inicializadas");

    // # Mutex #
    pthread_mutex_init(&mutex_new, NULL);
    pthread_mutex_init(&mutex_ready, NULL);
    pthread_mutex_init(&mutex_block, NULL);
    pthread_mutex_init(&mutex_exec, NULL);
    pthread_mutex_init(&mutex_cpus, NULL);
    pthread_mutex_init(&mutex_exit, NULL);

    //# Semáforos #
    sem_init(&sem_procesos_new, 0, 0);
    sem_init(&sem_procesos_ready, 0, 0);
    sem_init(&sem_cpus_libres, 0, 0);


    //# Proceso inicial (PID 0) #
    char* path_inicial = argv[2];
    t_pcb* pcb_inicial = crear_pcb(path_inicial, 0);

    log_info(logger, "## (%d) Se crea el proceso - Estado: NEW", pcb_inicial->pid);

    //Agrego a new
    pthread_mutex_lock(&mutex_new);
    queue_push(cola_new, pcb_inicial);
    pthread_mutex_unlock(&mutex_new);

    //Aviso que hay un proceso en NEW, para el planificador a largo plazo
    sem_post(&sem_procesos_new);

    //# Hilos de planificación #
    pthread_t hilo_largo_plazo;
    pthread_create(&hilo_largo_plazo, NULL, planificador_largo_plazo, NULL);
    pthread_detach(hilo_largo_plazo);

    pthread_t hilo_corto_plazo;
    pthread_create(&hilo_corto_plazo, NULL, planificador_corto_plazo, NULL);
    pthread_detach(hilo_corto_plazo);    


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