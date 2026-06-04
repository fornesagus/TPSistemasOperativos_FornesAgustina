
#include "kernel_scheduler.h"
#include <stdbool.h>

t_log *logger; // global para que los planificadores lo puedan usar

char *algoritmo_planificacion;
char **algoritmos_cmn;
int rr_quantum;
int conexion_memoria;


static int contador_pid = 0;
static int contador_cpu = 0;

t_list *cpus_conectadas;
t_list *ios_conectadas;
t_list* lista_mutex;

// COLAS
t_queue *cola_new;
t_queue *cola_ready;
t_queue *cola_block;
t_queue *cola_exit;

// MUTEX
pthread_mutex_t mutex_mutexes;
pthread_mutex_t mutex_new;
pthread_mutex_t mutex_ready;
pthread_mutex_t mutex_block;
pthread_mutex_t mutex_exec;
pthread_mutex_t mutex_CPUs; // para protejer la lista de cpus_conectadas
pthread_mutex_t mutex_exit;
pthread_mutex_t mutex_IOs;

// SEMAFOROS - contador
sem_t sem_procesos_new;
sem_t sem_procesos_ready;
sem_t sem_cpus_libres;

int generar_pid()
{
    return contador_pid++;
}

t_pcb *crear_pcb(char *path, int prioridad)
{
    t_pcb *pcb = malloc(sizeof(t_pcb));

    pcb->pid = generar_pid();
    pcb->pc = 0;
    pcb->prioridad = prioridad;
    pcb->estado = NEW;
    pcb->path = strdup(path); // Duplicamos el string para que tenga su propia memoria
    return pcb;
}

char *estado_a_string(estadoProceso estado)
{
    switch (estado)
    {
    case NEW:
        return "NEW";
    case READY:
        return "READY";
    case EXEC:
        return "EXEC";
    case BLOCK:
        return "BLOCK";
    case SUSP_READY:
        return "SUSP. READY";
    case SUSP_BLOCK:
        return "SUSP. BLOCK";
    case EXIT:
        return "EXIT";
    default:
        return "UNKNOWN";
    }
}

t_cpu *obtener_cpu_libre()
{
    pthread_mutex_lock(&mutex_CPUs);

    for (int i = 0; i < list_size(cpus_conectadas); i++)
    {
        t_cpu *cpu = list_get(cpus_conectadas, i);

        if (cpu->libre)
        {
            cpu->libre = false;
            pthread_mutex_unlock(&mutex_CPUs);
            return cpu;
        }
    }

    pthread_mutex_unlock(&mutex_CPUs);
    return NULL;
}

void avisar_creacion_proceso_a_memoria(t_pcb *pcb)
{
    t_paquete *paquete = crear_paquete(OP_KS_KM_NEW_PROCESS, crear_buffer());

    agregar_a_paquete(paquete, &(pcb->pid), sizeof(int));

    // +1 para mandar también el '\0' del string
    agregar_a_paquete(paquete, pcb->path, strlen(pcb->path) + 1);

    enviar_paquete(paquete, conexion_memoria);
    destruir_paquete(paquete);

    log_debug(logger, "Se informó a Kernel Memory la creación del PID %d con path %s",
              pcb->pid,
              pcb->path);
}

// Planificacion LARGO Y CORTO PLAZO
void *planificador_largo_plazo(void *arg)
{
    while (1)
    {
        sem_wait(&sem_procesos_new); // cuando hay algo en la cola new "se despierta"

        pthread_mutex_lock(&mutex_new);
        t_pcb *pcb = queue_pop(cola_new);
        pthread_mutex_unlock(&mutex_new);

        cambiar_estado(pcb, READY);

        pthread_mutex_lock(&mutex_ready);
        queue_push(cola_ready, pcb);
        pthread_mutex_unlock(&mutex_ready);

        sem_post(&sem_procesos_ready); // para el de corto plazo
    }

    return NULL;
}

void *planificador_corto_plazo(void *arg)
{
    while (1)
    {
        sem_wait(&sem_cpus_libres);
        sem_wait(&sem_procesos_ready); // Espera que una CPU esté disponible

        pthread_mutex_lock(&mutex_ready);
        t_pcb *pcb = queue_pop(cola_ready);
        pthread_mutex_unlock(&mutex_ready);

        t_cpu *cpu = obtener_cpu_libre();

        if (cpu == NULL)
        {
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

        if (strcmp(algoritmo_planificacion, "RR") == 0)
        {
            pthread_t t_quantum;
            pthread_create(&t_quantum, NULL, reloj_quantum, cpu); // le paso cpu pq necesita saber el socket_interrupt y pcb que esta ejecutando
            pthread_detach(t_quantum);
        }
    }

    return NULL;
}

void *reloj_quantum(void *arg)
{
    t_cpu *cpu = (t_cpu *)arg;

    usleep(rr_quantum * 1000);

    pthread_mutex_lock(&mutex_CPUs);

    t_pcb *pcb = cpu->pcb_ejecutando;

    if (pcb == NULL)
    {
        log_debug(logger, "RR: venció quantum en CPU %d, pero la CPU ya no tiene PCB ejecutando", cpu->id_cpu);
        pthread_mutex_unlock(&mutex_CPUs);
        return NULL;
    }

    if (pcb->estado != EXEC)
    {
        log_debug(logger, "RR: venció quantum para PID %d, pero ya no está en EXEC", pcb->pid);
        pthread_mutex_unlock(&mutex_CPUs);
        return NULL;
    }

    if (pcb != NULL && pcb->estado == EXEC)
    {
        // Enviar interrupción a CPU
        interrumpir_cpu_por_quantum(cpu, pcb->pid);
    }

    pthread_mutex_unlock(&mutex_CPUs);
    return NULL;
}

void cambiar_estado(t_pcb *pcb, estadoProceso nuevo_estado)
{
    estadoProceso anterior = pcb->estado;
    pcb->estado = nuevo_estado;

    log_info(logger,
             "## (%d) Pasa del estado %s al estado %s",
             pcb->pid,
             estado_a_string(anterior),
             estado_a_string(nuevo_estado));
}

void interrumpir_cpu_por_quantum(t_cpu *cpu, int pid)
{
    t_paquete *paquete = crear_paquete(OP_KS_CPU_INTERRUPT_CLOCK, crear_buffer());

    agregar_a_paquete(paquete, &pid, sizeof(int));

    enviar_paquete(paquete, cpu->socket_interrupt);
    destruir_paquete(paquete);
}

void manejar_init_proc(t_cpu *cpu)
{
    t_pcb *pcb_actual = cpu->pcb_ejecutando;

    if (pcb_actual == NULL)
    {
        log_error(logger, "CPU %d envió INIT_PROC pero no tiene PCB ejecutando", cpu->id_cpu);
        return;
    }

    // El paquete que manda CPU debería tener: [path_nuevo_proceso, prioridad]
    t_list *valores = recibir_paquete(cpu->socket_dispatch);

    if (list_size(valores) < 2)
    {
        log_error(logger, "INIT_PROC inválido: faltan parámetros");
        list_destroy_and_destroy_elements(valores, free);
        return;
    }

    char *path_nuevo = strdup((char *)list_get(valores, 1));
    int prioridad = *((int *)list_get(valores, 2));

    log_info(logger, "## (%d) - Solicitó syscall: INIT_PROC", pcb_actual->pid);

    t_pcb *nuevo_pcb = crear_pcb(path_nuevo, prioridad);

    log_info(logger,
             "## (%d) Se crea el proceso - Estado: NEW",
             nuevo_pcb->pid);

    avisar_creacion_proceso_a_memoria(nuevo_pcb);

    pthread_mutex_lock(&mutex_new);
    queue_push(cola_new, nuevo_pcb);
    pthread_mutex_unlock(&mutex_new);

    sem_post(&sem_procesos_new);

    free(path_nuevo);
    list_destroy_and_destroy_elements(valores, free);

    // INIT_PROC crea otro proceso, pero el proceso actual NO se bloquea ni finaliza. La CPU debería seguir ejecutando el proceso actual.
}

void manejar_exit(t_cpu *cpu)
{
    t_pcb *pcb = cpu->pcb_ejecutando;

    
    // CPU manda un paquete junto con el opcode de EXIT. No lo usamos pero hay que "consumirlo" para no dejar basura en el socket
        
    t_list* valores = recibir_paquete(cpu->socket_dispatch);
    list_destroy_and_destroy_elements(valores, free);

    if (pcb == NULL)
    {
        log_error(logger, "CPU %d aviso EXIT pero no tenia PCB ejecutando", cpu->id_cpu);
        return;
    }

    log_info(logger, "## (%d) - Solicitó syscall: EXIT", pcb->pid);

    cambiar_estado(pcb, EXIT);

    pthread_mutex_lock(&mutex_exit);
    queue_push(cola_exit, pcb);
    pthread_mutex_unlock(&mutex_exit);

    log_info(logger, "## (%d) finalizó su ejecución con motivo de SUCCESS", pcb->pid);

    liberar_cpu(cpu);
}

void manejar_quantum_completo(t_cpu *cpu)
{
    t_pcb *pcb = cpu->pcb_ejecutando;

    // CPU devuelve un paquete cuando fue interrumpida por quantum: [pid, motivo_interrupcion]
    t_list* valores = recibir_paquete(cpu->socket_dispatch);

    if (list_size(valores) >= 2)
    {
        int pid_recibido = *((int*) list_get(valores, 0));
        int motivo = *((int*) list_get(valores, 1));

        log_debug(logger,
                  "CPU %d devolvio PID %d por interrupcion. Motivo: %d",
                  cpu->id_cpu,
                  pid_recibido,
                  motivo);
    }

    list_destroy_and_destroy_elements(valores, free);

    if (pcb == NULL)
    {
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

void manejar_io_desde_cpu(t_cpu *cpu)
{
    t_pcb *pcb = cpu->pcb_ejecutando;

    if (pcb == NULL)
    {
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

void enviar_dispatch_a_cpu(t_cpu *cpu, t_pcb *pcb)
{
    t_paquete *paquete = crear_paquete(OP_KS_CPU_DISPATCH, crear_buffer());

    agregar_a_paquete(paquete, &(pcb->pid), sizeof(int));
    //agregar_a_paquete(paquete, &(pcb->pc), sizeof(int));

    enviar_paquete(paquete, cpu->socket_dispatch);
    destruir_paquete(paquete);
}

void liberar_cpu(t_cpu *cpu)
{ // Cuando este ejecutando y vaya a EXIT, BLOCK o corte por quantum
    pthread_mutex_lock(&mutex_CPUs);

    cpu->libre = true;
    cpu->pcb_ejecutando = NULL;

    pthread_mutex_unlock(&mutex_CPUs);

    sem_post(&sem_cpus_libres);
}

// Atender CPU y IO
void *atender_cpu(void *arg)
{
    int socket_cpu = *(int *)arg;
    free(arg);

    t_cpu *cpu = malloc(sizeof(t_cpu));

    cpu->id_cpu = contador_cpu++;
    cpu->socket_dispatch = socket_cpu;
    cpu->socket_interrupt = socket_cpu;
    cpu->libre = true;
    cpu->pcb_ejecutando = NULL;

    pthread_mutex_lock(&mutex_CPUs);
    list_add(cpus_conectadas, cpu);
    pthread_mutex_unlock(&mutex_CPUs);

    log_info(logger, "## CPU %d Conectada", cpu->id_cpu);

    sem_post(&sem_cpus_libres);

    while (1)
    {
        int cod_op = recibir_cod_op(socket_cpu);

        if (cod_op == -1)
        {
            log_info(logger, "CPU %d Desconectada", cpu->id_cpu);
            break;
        }
        // Poner respuestas de CPU
        // Syscall, fin de proceso, bloquero por IO, etc
        switch (cod_op)
        {
        case OP_CPU_KS_QUANTUM:
            manejar_quantum_completo(cpu);
            break;
        case OP_CPU_KS_SLEEP_REQUEST:
            manejar_sleep(cpu);
            break;

        case OP_CPU_KS_STDIN_REQUEST:
            manejar_stdin(cpu);
            break;

        case OP_CPU_KS_STDOUT_REQUEST:
            manejar_stdout(cpu);
            break;

        case OP_CPU_KS_INIT_PROC_REQUEST:
            manejar_init_proc(cpu);
            break;

        case OP_CPU_KS_EXIT_REQUEST:
            manejar_exit(cpu);
            break;
            
        case OP_CPU_KS_MUTEX_CREATE_REQUEST:
            manejar_mutex_create(cpu);
            break;

        case OP_CPU_KS_MUTEX_LOCK_REQUEST:
            manejar_mutex_lock(cpu);
            break;

        case OP_CPU_KS_MUTEX_UNLOCK_REQUEST:
            manejar_mutex_unlock(cpu);
            break;

        default:
            log_error(logger, "Opcode no reconocido desde CPU: %d", cod_op);
            break;
        }
    }

    close(socket_cpu);
    return NULL;
}

void *atender_io(void *arg)
{
    int socket_io = *(int*) arg;
    free(arg);

    t_io_kernel* io = malloc(sizeof(t_io_kernel));
    io->socket = socket_io;
    io->libre = true;
    io->pcb_bloqueado = NULL;

    bool registrada = false;

    while (1) {
        int cod_op = recibir_cod_op(socket_io);

        if (cod_op == -1) {
            log_info(logger, "IO desconectada");
            break;
        }

        switch (cod_op) {
            case OP_IO_KS_REGISTER: {
                t_list* valores = recibir_paquete(socket_io);

                char* tipo = strdup((char*) list_get(valores, 0));

                io->tipo = tipo_io_desde_string(tipo);

                pthread_mutex_lock(&mutex_IOs);
                list_add(ios_conectadas, io);
                pthread_mutex_unlock(&mutex_IOs);

                registrada = true;

                log_info(logger, "## IO %s conectada correctamente", tipo);

                free(tipo);
                list_destroy_and_destroy_elements(valores, free);
                break;
            }

            case OP_KS_IO_SLEEP_DONE:
                finalizar_io(io);
                break;

            case OP_KS_IO_STDIN_RESP: {
                /*
                    IO STDIN devuelve los bytes leídos.
                    Para checkpoint 2 podemos recibirlos y desbloquear.
                    Para checkpoint 3: mandar esos bytes a Memory con OP_KS_KM_WRITE.
                */

                t_list* valores = recibir_paquete(socket_io);

                // void* datos = list_get(valores, 0);

                list_destroy_and_destroy_elements(valores, free);

                finalizar_io(io);
                break;
            }

            case OP_IO_STDOUT_DONE:
                finalizar_io(io);
                break;

            default:
                log_error(logger, "Opcode no reconocido desde IO: %d", cod_op);
                break;
        }
    }

    if (!registrada) {
        free(io);
    }

    close(socket_io);
    return NULL;
}

tipo_io_KS tipo_io_desde_string(char* tipo) {
    if (strcmp(tipo, "STDIN") == 0) {
        return IO_STDIN;
    }

    if (strcmp(tipo, "STDOUT") == 0) {
        return IO_STDOUT;
    }

    if (strcmp(tipo, "SLEEP") == 0) {
        return IO_SLEEP;
    }

    log_error(logger, "Tipo de IO desconocido: %s", tipo);
    return -1;
}
// ## esto hace BLOCK → READY
void finalizar_io(t_io_kernel* io) {
    if (io == NULL) {
        log_error(logger, "Se intentó finalizar una IO nula");
        return;
    }

    t_pcb* pcb = io->pcb_bloqueado;

    if (pcb == NULL) {
        log_error(logger, "La IO finalizó pero no tenía PCB bloqueado asociado");
        io->libre = true;
        return;
    }

    log_info(logger, "## (%d) finalizó IO y pasa a READY", pcb->pid);

    cambiar_estado(pcb, READY);

    pthread_mutex_lock(&mutex_ready);
    queue_push(cola_ready, pcb);
    pthread_mutex_unlock(&mutex_ready);

    io->pcb_bloqueado = NULL;
    io->libre = true;

    sem_post(&sem_procesos_ready);
}

t_io_kernel* io_libre(tipo_io_KS tipo) {
    pthread_mutex_lock(&mutex_IOs);

    for (int i = 0; i < list_size(ios_conectadas); i++) {
        t_io_kernel* io = list_get(ios_conectadas, i);

        if (io->tipo == tipo && io->libre) {
            io->libre = false;
            pthread_mutex_unlock(&mutex_IOs);
            return io;
        }
    }

    pthread_mutex_unlock(&mutex_IOs);
    return NULL;
}
// ## EXEC → BLOCK
void bloqueado_io(t_cpu* cpu) {
    t_pcb* pcb = cpu->pcb_ejecutando;

    if (pcb == NULL) {
        log_error(logger, "CPU %d pidió IO pero no tenía PCB ejecutando", cpu->id_cpu);
        return;
    }

    cambiar_estado(pcb, BLOCK);

    pthread_mutex_lock(&mutex_block);
    queue_push(cola_block, pcb);
    pthread_mutex_unlock(&mutex_block);

    liberar_cpu(cpu);
}

void manejar_sleep(t_cpu* cpu) {
    t_pcb* pcb = cpu->pcb_ejecutando;

    if (pcb == NULL) {
        log_error(logger, "CPU %d pidió SLEEP pero no tenía PCB ejecutando", cpu->id_cpu);
        return;
    }

    t_list* valores = recibir_paquete(cpu->socket_dispatch);

    if (list_size(valores) < 1) {
        log_error(logger, "SLEEP inválido: faltan parámetros");
        list_destroy_and_destroy_elements(valores, free);
        return;
    }

    int tiempo = *((int*) list_get(valores, 1));

    log_info(logger, "## (%d) - Solicitó syscall: SLEEP", pcb->pid);

    t_io_kernel* io = io_libre(IO_SLEEP);

    if (io == NULL) {
        log_error(logger, "No hay IO SLEEP disponible");
        list_destroy_and_destroy_elements(valores, free);
        return;
    }

    bloqueado_io(cpu);

    io->pcb_bloqueado = pcb;

    t_paquete* paquete = crear_paquete(OP_KS_IO_SLEEP, crear_buffer());

    agregar_a_paquete(paquete, &tiempo, sizeof(int));
    agregar_a_paquete(paquete, &(pcb->pid), sizeof(int));

    enviar_paquete(paquete, io->socket);

    destruir_paquete(paquete);
    list_destroy_and_destroy_elements(valores, free);
}

void manejar_stdin(t_cpu* cpu) {
    t_pcb* pcb = cpu->pcb_ejecutando;

    if (pcb == NULL) {
        log_error(logger, "CPU %d pidió STDIN pero no tenía PCB ejecutando", cpu->id_cpu);
        return;
    }

    t_list* valores = recibir_paquete(cpu->socket_dispatch);

    if (list_size(valores) < 2) {
        log_error(logger, "STDIN inválido: faltan parámetros");
        list_destroy_and_destroy_elements(valores, free);
        return;
    }

    //int direccion_logica = *((int*) list_get(valores, 0));
    int tamanio = *((int*) list_get(valores, 1));

    log_info(logger, "## (%d) - Solicitó syscall: STDIN", pcb->pid);

    t_io_kernel* io = io_libre(IO_STDIN);

    if (io == NULL) {
        log_error(logger, "No hay IO STDIN disponible");
        list_destroy_and_destroy_elements(valores, free);
        return;
    }

    bloqueado_io(cpu);

    io->pcb_bloqueado = pcb;

    t_paquete* paquete = crear_paquete(OP_KS_IO_STDIN, crear_buffer());

    agregar_a_paquete(paquete, &tamanio, sizeof(int));
    agregar_a_paquete(paquete, &(pcb->pid), sizeof(int));

    enviar_paquete(paquete, io->socket);

    destruir_paquete(paquete);
    list_destroy_and_destroy_elements(valores, free);
}

void manejar_stdout(t_cpu* cpu) {
    t_pcb* pcb = cpu->pcb_ejecutando;

    if (pcb == NULL) {
        log_error(logger, "CPU %d pidió STDOUT pero no tenía PCB ejecutando", cpu->id_cpu);
        return;
    }

    t_list* valores = recibir_paquete(cpu->socket_dispatch);

    if (list_size(valores) < 2) {
        log_error(logger, "STDOUT inválido: faltan parámetros");
        list_destroy_and_destroy_elements(valores, free);
        return;
    }

    int direccion_logica = *((int*) list_get(valores, 0));
    int tamanio = *((int*) list_get(valores, 1));

    log_info(logger, "## (%d) - Solicitó syscall: STDOUT", pcb->pid);

    t_io_kernel* io = io_libre(IO_STDOUT);

    if (io == NULL) {
        log_error(logger, "No hay IO STDOUT disponible");
        list_destroy_and_destroy_elements(valores, free);
        return;
    }

    bloqueado_io(cpu);

    io->pcb_bloqueado = pcb;

   
    //Memory todavia no esta del todo hecha, desp se reemplaza por OP_KS_KM_READ.
    //lo hacemos mockeado

    char* contenido_mock = "STDOUT MOCK";
    int size = strlen(contenido_mock);

    t_paquete* paquete = crear_paquete(OP_KS_IO_STDOUT, crear_buffer());

    agregar_a_paquete(paquete, contenido_mock, size);
    agregar_a_paquete(paquete, &size, sizeof(int));
    agregar_a_paquete(paquete, &(pcb->pid), sizeof(int));

    enviar_paquete(paquete, io->socket);

    destruir_paquete(paquete);
    list_destroy_and_destroy_elements(valores, free);


    //Más adelante direccion_logica y tamanio se usan para pedirle a Memory.
    
    (void) direccion_logica;
    (void) tamanio;
}

//REVISAR ESTAS FUNCIONES DE MUTEX
void manejar_mutex_create(t_cpu* cpu) {
    t_list* valores = recibir_paquete(cpu->socket_dispatch);
    char* nombre = strdup((char*) list_get(valores, 1));

    pthread_mutex_lock(&mutex_mutexes);

    t_mutex_kernel* existente = buscar_mutex(nombre);

    if (existente == NULL) {
        t_mutex_kernel* nuevo = malloc(sizeof(t_mutex_kernel));
        nuevo->nombre = strdup(nombre);
        nuevo->pid_proceso_actual = -1;
        nuevo->cola_bloqueados = queue_create();
        list_add(lista_mutex, nuevo);
    }

    pthread_mutex_unlock(&mutex_mutexes);

    log_info(logger, "## (%d) - Solicitó syscall: MUTEX_CREATE", cpu->pcb_ejecutando->pid);

    free(nombre);
    list_destroy_and_destroy_elements(valores, free);
}


void manejar_mutex_lock(t_cpu* cpu) {
    t_pcb* pcb = cpu->pcb_ejecutando;

    t_list* valores = recibir_paquete(cpu->socket_dispatch);
    char* nombre = strdup((char*) list_get(valores, 1));    

    pthread_mutex_lock(&mutex_mutexes);

    t_mutex_kernel* mutex = buscar_mutex(nombre);

    if (mutex == NULL) {
        mutex = malloc(sizeof(t_mutex_kernel));
        mutex->nombre = strdup(nombre);
        mutex->pid_proceso_actual = -1;
        mutex->cola_bloqueados = queue_create();
        list_add(lista_mutex, mutex);
    }

    if (mutex->pid_proceso_actual == -1) {
        mutex->pid_proceso_actual = pcb->pid;

        pthread_mutex_unlock(&mutex_mutexes);

        log_info(logger, "## (%d) Toma el Mutex %s", pcb->pid, nombre);
    } else {
        queue_push(mutex->cola_bloqueados, pcb);

        pthread_mutex_unlock(&mutex_mutexes);

        log_info(logger, "## (%d) - Solicitó syscall: MUTEX_LOCK", pcb->pid);

        cambiar_estado(pcb, BLOCK);

        pthread_mutex_lock(&mutex_block);
        queue_push(cola_block, pcb);
        pthread_mutex_unlock(&mutex_block);

        liberar_cpu(cpu);
    }

    free(nombre);
    list_destroy_and_destroy_elements(valores, free);
}

void manejar_mutex_unlock(t_cpu* cpu) {
    t_pcb* pcb = cpu->pcb_ejecutando;

    t_list* valores = recibir_paquete(cpu->socket_dispatch);
    char* nombre = strdup((char*) list_get(valores, 1));

    pthread_mutex_lock(&mutex_mutexes);

    t_mutex_kernel* mutex = buscar_mutex(nombre);

    if (mutex == NULL || mutex->pid_proceso_actual != pcb->pid) {
        pthread_mutex_unlock(&mutex_mutexes);
        log_error(logger, "PID %d intentó liberar mutex %s que no posee", pcb->pid, nombre);
        free(nombre);
        list_destroy_and_destroy_elements(valores, free);
        return;
    }

    log_info(logger, "## (%d) Libera el Mutex %s", pcb->pid, nombre);

    if (queue_is_empty(mutex->cola_bloqueados)) {
        mutex->pid_proceso_actual = -1;
    } else {
        t_pcb* desbloqueado = queue_pop(mutex->cola_bloqueados);
        mutex->pid_proceso_actual = desbloqueado->pid;

        cambiar_estado(desbloqueado, READY);

        pthread_mutex_lock(&mutex_ready);
        queue_push(cola_ready, desbloqueado);
        pthread_mutex_unlock(&mutex_ready);

        sem_post(&sem_procesos_ready);

        log_info(logger, "## (%d) Toma el Mutex %s", desbloqueado->pid, nombre);
    }

    pthread_mutex_unlock(&mutex_mutexes);

    free(nombre);
    list_destroy_and_destroy_elements(valores, free);
}

t_mutex_kernel* buscar_mutex(char* nombre) {
    for (int i = 0; i < list_size(lista_mutex); i++) {
        t_mutex_kernel* mutex = list_get(lista_mutex, i);

        if (strcmp(mutex->nombre, nombre) == 0) {
            return mutex;
        }
    }

    return NULL;
}

// ======== MAIN ========
int modulos_permitidos[] = {MODULE_CPU, MODULE_IO};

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

    char *ip_memoria = config_get_string_value(config, "IP_MEMORIA");
    char *puerto_memoria = config_get_string_value(config, "PUERTO_MEMORIA");
    char *puerto_kernel = config_get_string_value(config, "PUERTO_ESCUCHA");

    // para planificacion
    algoritmo_planificacion = config_get_string_value(config, "PLANIFICATION_ALGORITHM");
    algoritmos_cmn = config_get_array_value(config, "QUEUES_ALGORITHMS");
    rr_quantum = config_get_int_value(config, "RR_QUANTUM");

    log_info(logger, "Iniciando Kernel Scheduler...");

    // # Conexión a memoria #
    conexion_memoria = crear_conexion(ip_memoria, puerto_memoria, logger);
    if (conexion_memoria == -1)
    {
        log_error(logger, "No se pudo conectar a Kernel Memory");
        return EXIT_FAILURE;
    }

    log_info(logger, "## Conectado a Kernel Memory");

    handshake_cliente(MODULE_KERNEL_SCHEDULER, conexion_memoria, logger, "KERNEL MEMORIA");
    // handshake_cliente(1, conexion_memoria, logger, "MEMORIA");

    // # Creacion colas #
    cola_new = queue_create();
    cola_ready = queue_create();
    cola_block = queue_create();
    cola_exit = queue_create();

    cpus_conectadas = list_create();
    ios_conectadas = list_create();
    

    log_info(logger, "Colas inicializadas");

    // # Mutex #
    lista_mutex = list_create();
    pthread_mutex_init(&mutex_mutexes, NULL);

    pthread_mutex_init(&mutex_new, NULL);
    pthread_mutex_init(&mutex_ready, NULL);
    pthread_mutex_init(&mutex_block, NULL);
    pthread_mutex_init(&mutex_exec, NULL);
    pthread_mutex_init(&mutex_CPUs, NULL);
    pthread_mutex_init(&mutex_exit, NULL);
    pthread_mutex_init(&mutex_IOs, NULL);

    // # Semáforos #
    sem_init(&sem_procesos_new, 0, 0);
    sem_init(&sem_procesos_ready, 0, 0);
    sem_init(&sem_cpus_libres, 0, 0);

    // # Proceso inicial (PID 0) #
    char *path_inicial = argv[2];
    t_pcb *pcb_inicial = crear_pcb(path_inicial, 0);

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

    pthread_t hilo_corto_plazo;
    pthread_create(&hilo_corto_plazo, NULL, planificador_corto_plazo, NULL);
    pthread_detach(hilo_corto_plazo);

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