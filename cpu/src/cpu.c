#include "cpu.h"
typedef enum {
    RECIBIR_PID
} module_process;

typedef struct 
{
    int instruccion;
    int var1;
    int var2;
}instruction;

typedef enum
{
    INSTRUCCION_NOOP,
    INSTRUCCION_SET,
    INSTRUCCION_MOV_IN,
    INSTRUCCION_MOV_OUT,
    INSTRUCCION_SUM,
    INSTRUCCION_SUB,
    INSTRUCCION_JNZ,
    INSTRUCCION_COPY_MEM
} instruccionCPU_code;
typedef enum
{
    INSTRUCCION_MUTEX_CREATE,
    INSTRUCCION_MUTEX_LOCK,
    INSTRUCCION_MUTEX_UNLOCK,
    INSTRUCCION_MEM_ALLOC,
    INSTRUCCION_MEM_FREE,
    INSTRUCCION_SLEEP,
    INSTRUCCION_STDOUT,
    INSTRUCCION_STDIN,
    INSTRUCCION_INIT_PROC,
    INSTRUCCION_EXIT
} instruccionSycall_code;

t_config* config;
t_log* logger;

t_exec_context* g_contexto_ejecucion;// Contexto de ejecución global para el proceso actual.
uint32_t g_pid_actual; 
int socket_conexion_kernel_memory;

int main(int argc, char* argv[]) {

    if(argc < 2){
        printf("Uso: ./cpu [config] [id_proceso]\n");
        return EXIT_FAILURE;
    }

    int id_cpu = atoi(argv[2]);
    char nombre_cpu_log[32];
    snprintf(nombre_cpu_log, sizeof(nombre_cpu_log), "CPU-id[%d].log", id_cpu);

    logger = log_create(nombre_cpu_log, "CPU", 1, LOG_LEVEL_INFO);
    config = config_create(argv[1]);

    pthread_t hilo_kernel_memory, hilo_memory_stick, hilo_kernel_scheduler;

    pthread_create(&hilo_kernel_memory, NULL, conexion_kernel_memory, NULL);
    pthread_create(&hilo_memorystick, NULL, conexion_memory_stick, NULL);
    pthread_create(&hilo_kernel_scheduler, NULL, conexion_kernel_scheduler, NULL);

    

    

    log_info(logger, "Iniciando CPU...");
    //--------------------------------------------------------------------
    // conexión a memoria
    
    int conexion_memoria = crear_conexion(ip_memoria, puerto_memoria, logger);

    if(conexion_memoria == -1){
        log_error(logger, "No se pudo conectar a memoria");
        return EXIT_FAILURE;
    }

    log_info(logger, "Conectado a Kernel Memory");

    handshake_cliente(MODULE_CPU, conexion_memoria, logger, "Kernel Memory");
    //--------------------------------------------------------------------
    // conexión a kernel scheduler
    int conexion_kernel = crear_conexion(ip_kernel, puerto_kernel, logger);

    if(conexion_kernel == -1){
        log_error(logger, "No se pudo conectar a Kernel Scheduler");
        return EXIT_FAILURE;
    }

    log_info(logger, "Conectado a Kernel Scheduler");

    handshake_cliente(MODULE_CPU, conexion_kernel, logger, "Kernel Scheduler");
    //--------------------------------------------------------------------
    // conexion a memory_stick

    int conexion_memorystick = crear_conexion(ip_memorystick, puerto_memorystick, logger);

if(conexion_memorystick == -1){
    log_error(logger, "No se pudo conectar a Memory Stick");
    return EXIT_FAILURE;
}

log_info(logger, "Conectado a Memory Stick");

handshake_cliente(MODULE_CPU, conexion_memorystick, logger, "Memory Stick");
    //--------------------------------------------------------------------
    //FLUJO
    //KS -> (PID) -> CPU
    //CPU -> (PID) -> KM
    //KM ->(CONTEXTO) -> CPU
    //CPU LABUREEE
    //INTERRUPCION??
    //----------------------------------------------------------------------

    //OBVIAMENTE EN ESTE BOCETO NOS HACE FALTA QUE CADA VEZ QUE ENVIAMOS TAMBIEN ENVIARLO CON UN CODIGO DE OPERACION




    //OBTENCION DE PID (KS -> PID)
    

    int codOP;
    int tam;
    int pid;
    void* buffer;
    t_exec_context* registros;
    instruction instruccionActual;
    //[RECIBIR_PID][TAMAÑO][PID]
    recv(conexion_kernel,&codOP, sizeof(int), MSG_WAITALL );

    if(codOP!= RECIBIR_PID){
        //ERRPR
    }
    
    recv(conexion_kernel,&tam,sizeof(int),MSG_WAITALL);
    //se obtuvo el pid
    recv(conexion_kernel,&pid,tam,MSG_WAITALL);
    //enviar pid a KM
    send(conexion_memoria,&pid,sizeof(int),MSG_WAITALL);
    //recivir CONTEXTO-----------------
    //[codOP][TAMAÑO DEL FLUJO DE REGISTROS][FLUJO DE TODOS LOS REGISTROS]
    recv(conexion_memoria,&codOP,sizeof(int),MSG_WAITALL);
    recv(conexion_memoria,&tam,sizeof(int),MSG_WAITALL);
    recv(conexion_memoria,&buffer,tam,MSG_WAITALL);

    registros = desserealizacion(buffer);
    //enviar el pc a km
    send(conexion_memoria,&r(egistros->PC), sizeof(uint32_t),MSG_WAITALL);
    //recivimos la instruccion---------------------------------------------------
    //[codOP][tam][INSTRUCCION ej: SET AX 6]
    recv(conexion_memoria,&codOP,sizeof(int),MSG_WAITALL);
    recv(conexion_memoria,&tam,sizeof(int),MSG_WAITALL);
    recv(conexion_memoria,&buffer,tam,MSG_WAITALL);
    //desserealizacion de la instruccion
    instruccionActual = desserealizacion(buffer);

    //YA TENEMOS ALGO ASI
//     typedef struct 
// {
//     INT = INSTRUCCION_SET;
//     int var1 = 4;
//     int var2 = 2;
// }instruction;



    //========DECODE================================================
    //==============================================================
    switch (instruccionActual.instruccion)
    {
    case INSTRUCCION_NOOP:
        /* code */
        break;
    case INSTRUCCION_SET:
        /* code */
        break;
    case INSTRUCCION_MOV_IN:
        /* code */
        break;
    case INSTRUCCION_MOV_OUT:
        /* code */
        break;
    case INSTRUCCION_SUM:
        /* code */
        break;
    case INSTRUCCION_SUB:
        /* code */
        break;
    case INSTRUCCION_JNZ:
        /* code */
        break;
    case INSTRUCCION_COPY_MEM:
        /* code */
        break;
    case INSTRUCCION_MUTEX_CREATE:
        /* code */
        break;
    case INSTRUCCION_MUTEX_LOCK:
        /* code */
        break;
    case :<INSTRUCCION_MUTEX_UNLOCK
        /* code */
        break;
    case INSTRUCCION_MEM_ALLOC:
        /* code */
        break;
    case INSTRUCCION_MEM_FREE:
        /* code */
        break;
    case INSTRUCCION_SLEEP:
        /* code */
        break;
    case INSTRUCCION_STDOUT:
        /* code */
        break;
    case INSTRUCCION_STDIN:
        /* code */
        break;
    case INSTRUCCION_INIT_PROC:
        /* code */
        break;
    case INSTRUCCION_EXIT:
        /* code */
        break;
    
    
    default:
        break;
    }

    
    


    




    
    
    

    config_destroy(config);
    log_destroy(logger);

    return EXIT_SUCCESS;
}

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
    return NULL;

    while (1) {
        int cod_op = recibir_operacion(socket_conexion);
        if (cod_op <= 0) { 
            log_error(logger, "El servidor (kernel_scheduler) se ha desconectado o ha ocurrido un error al recibir la operación.");
            close(socket_conexion);

            return NULL;
        }

        switch (cod_op) {
            
            case OP_KM_CPU_CONTEXT_REQUEST_RESP: {
                t_list* valores = recibir_paquete(socket_conexion_kernel_memory);
                int pid = *(int*)list_get(valores, 0);
                if (pid != pid_actual) {
                    log_warning(logger, "El PID recibido en la respuesta de contexto no coincide con el PID actual. Se ignorará esta respuesta.");
                    list_destroy_and_destroy_elements(valores, free);
                    break;
                }
                pid_actual = pid;
                list_remove_and_destroy_element(valores,0,free); //para quitar el pid de la lista de valores y quedarnos solo con los registros.
                actualizar_contexto_ejecucion(valores); //actualiza el contexto de ejecución global con los registros recibidos de kernel memory.
                list_destroy_and_destroy_elements(valores, free);
                //damos paso a ejecutar ciclo de instruccion.// con un semaforo.
                //
            }    
            default:
                log_warning(logger, "Código de operación desconocido recibido: %d", cod_op);
                break;
        }



    }
    

}

void* conexion_memory_stick (void* args) {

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
    int pid_actual;//variable necesaria para manejar en caso de que se pida contexto, sucedda interrupcion, se cambie de procesos, llega contexto viejo.
    while (1) {
        int cod_op = recibir_operacion(socket_conexion);
        if (cod_op <= 0) { 
            log_error(logger, "El servidor (kernel_scheduler) se ha desconectado o ha ocurrido un error al recibir la operación.");
            close(socket_conexion);

            return NULL;
        }

        switch (cod_op) {
            case OP_KS_CPU_EXECUTE_PROCESS: {
                t_list* valores = recibir_paquete(socket_conexion);
                pid_actual = *(int*)list_get(valores, 0);
                log_info(logger, "PID a ejecutar: %d", pid_actual);
                list_destroy_and_destroy_elements(valores, free);

                t_paquete* request = crear_paquete(OP_CPU_KM_CONTEXT_REQUEST, crear_buffer());
                agregar_a_paquete(request, &pid_actual, sizeof(int));
                enviar_paquete(request, socket_conexion_kernel_memory); //avisamos a kernel memory que el cpu necesita el contexto de ejecución del proceso.
                destruir_paquete(request);
                break;
            }
            case OP_KS_CPU_INTERRUPT: {
                //marcar_interrupcion();//modifica una var global int interrupcion;
                //enviar_contexto_a_kernel_memory();cod op = OP_CPU_KM_CONTEXT_UPDATE.

                break;
            }
            
            default:
                log_warning(logger, "Código de operación desconocido recibido: %d", cod_op);
                break;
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
}

void actualizar_contexto_ejecucion(t_list* valores) {
    // Aquí iría la lógica para actualizar el contexto de ejecución global del CPU con los registros recibidos en la lista de valores.
    // Se asume que los valores están en un orden específico, por ejemplo: [PC, AX, BX, CX, DX, EAX, EBX, ECX, EDX, SI, DI]
    g_contexto_ejecucion->PC = *(uint32_t*)list_get(valores, 0);
    g_contexto_ejecucion->AX = *(uint8_t*)list_get(valores, 1);
    g_contexto_ejecucion->BX = *(uint8_t*)list_get(valores, 2);
    g_contexto_ejecucion->CX = *(uint8_t*)list_get(valores, 3);
    g_contexto_ejecucion->DX = *(uint8_t*)list_get(valores, 4);
    g_contexto_ejecucion->EAX = *(uint32_t*)list_get(valores, 5);
    g_contexto_ejecucion->EBX = *(uint32_t*)list_get(valores, 6);
    g_contexto_ejecucion->ECX = *(uint32_t*)list_get(valores, 7);
    g_contexto_ejecucion->EDX = *(uint32_t*)list_get(valores, 8);
    g_contexto_ejecucion->SI = *(uint32_t*)list_get(valores, 9);
    g_contexto_ejecucion->DI = *(uint32_t*)list_get(valores, 10);
}

void* ejecutar_ciclo_intruccion(void* args) {

    //wait(sem1) nos habilita check_interrupt() cuando no hay interrupciones.
    fetch();

    
    decode();
    execute();
    check_interrupt();

    

}

void fetch () {
    uint32_t pc= g_contexto_ejecucion->PC;
    t_paquete* paquete = crear_paquete(OP_CPU_KM_GET_INSTR, crear_buffer());
    agregar_a_paquete(paquete, &g_pid_actual, sizeof(uint32_t));
    agregar_a_paquete(paquete, &pc, sizeof(uint32_t));
    enviar_paquete(paquete, socket_conexion_kernel_memory);
    destruir_paquete(paquete);
    //wait(sem2) //nos habilita cunado KM nos envia la instruccion.


}

void decode () {

}