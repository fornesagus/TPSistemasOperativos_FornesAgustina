#include "cpu.h"
typedef enum {
    RECIBIR_PID
} module_process;

t_config* config;
t_log* logger;

t_exec_context* g_contexto_ejecucion;// Contexto de ejecución global para el proceso actual.
uint32_t g_pid_actual; 
t_instruccion* g_instruccion_actual;
int g_interrupcion_flag;
int socket_conexion_kernel_memory;
int socket_conexion_kernel_scheduler;
bool pc_se_a_modificado_por_instruccion_jnz = false;
t_motivo_interrupcion motivo_de_interrupcion = -1;
t_list* tabla_de_segmentos;


uint8_t memeoriaCheckpoint2[1024];

void* conexion_kernel_memory (void* args);
void* conexion_memory_stick (void* args);
void* conexion_kernel_scheduler (void* args);



int main(int argc, char* argv[]) {
    g_contexto_ejecucion = malloc(sizeof(t_exec_context));
    g_instruccion_actual = malloc(sizeof(t_instruccion));

    /* Inicializar campos para evitar accesos a basura */
    g_instruccion_actual->nombre = NULL;
    g_instruccion_actual->tokens = NULL;
    g_instruccion_actual->funcion = NULL;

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

    log_info(logger, "Iniciando CPU...");
    pthread_create(&hilo_kernel_memory, NULL, conexion_kernel_memory, NULL);
    pthread_create(&hilo_memory_stick, NULL, conexion_memory_stick, NULL);
    pthread_create(&hilo_kernel_scheduler, NULL, conexion_kernel_scheduler, NULL);

    pthread_join(hilo_kernel_memory, NULL);
    pthread_join(hilo_memory_stick, NULL);
    pthread_join(hilo_kernel_scheduler, NULL);

    return 0;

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
    

    while (1) {
        int cod_op = recibir_cod_op(socket_conexion);
        if (cod_op == 0) { 
            log_error(logger, "El servidor (kernel_Memory) se ha desconectado ");
            close(socket_conexion);

            return NULL;
        }
        else if (cod_op < 0) {
            log_error(logger, "Error al recibir la operación del cliente Kernel Memory.");
            close(socket_conexion);

            return NULL;
        }

        switch (cod_op) {
            
            case OP_KM_CPU_CONTEXT_REQUEST_RESP: {
                //ME LLEGA EL CONTEXTO DE PROCESO (TODOS LOS REGISTROS) 
                log_info(logger, "Contexto de ejecución recibido desde Kernel Memory");
                t_list* valores = recibir_paquete(socket_conexion_kernel_memory);
                uint32_t pid = *(uint32_t*)list_get(valores, 0);
                t_exec_context* contexto_recibido = deserializar_t_exec_context(list_get(valores, 1));

                //========TABLA DE SEGMENTOS=================
                // talba_de_segmentos = list_get(valores,2);

                // //=======IDEA================================
                // EJEMPLO

                // TABLA
                // ________________________________________________

                // [SEGMENTO | BASE | LIMITE]
                // [  0      |  0   |   100 ]
                // [  1      |  300 |   200 ]
                // [  2      |  800 |   150 ]

                // talba_de_segmentos = [seg0|seg1,seg2]

                // seg1 {
                //     base = 300;
                //     limite = 200;
                // }
                // ________________________________________________

                // LIST = [0,1,2]
                //===========================================
                if (pid != g_pid_actual) {
                    log_warning(logger, "El PID recibido en la respuesta de contexto no coincide con el PID actual. Se ignorará esta respuesta.");
                    list_destroy_and_destroy_elements(valores, free);
                    break;
                }
                g_pid_actual = pid;
                actualizar_contexto_ejecucion(contexto_recibido); //actualiza el contexto de ejecución global con los registros recibidos de kernel memory.
                log_info(logger,"contexto actualizado");
                list_destroy_and_destroy_elements(valores, free);
                fetch();
                //damos paso a ejecutar ciclo de instruccion.// con un semaforo.
                break;
                
            }
            case OP_KM_CPU_INSTR_REQUEST_RESP :{
                //ACA ME LLEGA EL STRING DE LA INSTRUCCION EJ; "SET AX 6"
                t_list* valores_paquete= recibir_paquete(socket_conexion_kernel_memory);
                g_instruccion_actual->nombre=(char*)list_get(valores_paquete,0);


                g_instruccion_actual->tokens = separarEnTokens(g_instruccion_actual->nombre);
                list_destroy(valores_paquete);
                decode();
               
                //“## PID: <PID> - Ejecutando: <INSTRUCCION> - <PARAMETROS>”
                log_info(logger, "## PID: <%d> - Ejecutando: <%s> - <>", g_pid_actual, g_instruccion_actual->nombre);
                execute();
                actualizarPC();//PC+1; ACTUALIZAR PC
                check_interrupt(); //SI NO HAY INTERRUPCION SE EJECUTA FETCH NUEVAMENTE CON EL PC NUEVO
                //SI HAY INTERRUPCION NO SE REALIZA FETCH
                //VIENE OTRO PROCESO              
               break;
            }    
            default:{
                log_warning(logger, "Código de operación desconocido recibido: %d", cod_op);
                break;
            }
                
        }



    }
    

}

void* conexion_memory_stick (void* args) {
    char* ip_memory_stick = config_get_string_value(config, "IP_MEMORY_STICK");
    char* puerto_memory_stick = config_get_string_value(config, "PUERTO_MEMORY_STICK");

    int socket_conexion= crear_conexion(ip_memory_stick, puerto_memory_stick, logger);
    if(socket_conexion == -1){
        log_error(logger, "No se pudo conectar a Memory Stick");
        return NULL;
    }
    if(handshake_cliente(MODULE_CPU, socket_conexion, logger, "Memory Stick") == -1){
        log_error(logger, "No se pudo realizar el handshake con Memory Stick");
        return NULL;
    }

    return NULL;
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
    socket_conexion_kernel_scheduler = socket_conexion;
    int pid_actual;//variable necesaria para manejar en caso de que se pida contexto, sucedda interrupcion, se cambie de procesos, llega contexto viejo.
    while (1) {
        int cod_op = recibir_cod_op(socket_conexion);
        if (cod_op <= 0) { 
            log_error(logger, "El servidor (kernel_scheduler) se ha desconectado o ha ocurrido un error al recibir la operación.");
            close(socket_conexion);

            return NULL;
        }

        switch (cod_op) {
            case OP_KS_CPU_DISPATCH: {
                t_list* valores = recibir_paquete(socket_conexion);
                pid_actual = *(int*)list_get(valores, 0);
                log_info(logger, "PID a ejecutar: %d", pid_actual);
                

                t_paquete* request = crear_paquete(OP_CPU_KM_CONTEXT_REQUEST, crear_buffer());
                agregar_a_paquete(request, &pid_actual, sizeof(int));
                enviar_paquete(request, socket_conexion_kernel_memory); //avisamos a kernel memory que el cpu necesita el contexto de ejecución del proceso.
                list_destroy_and_destroy_elements(valores, free);
                destruir_paquete(request);
                break;
            }
            case OP_KS_CPU_INTERRUPT_CLOCK: {
                t_list* lista = recibir_paquete(socket_conexion_kernel_scheduler);
                motivo_de_interrupcion = *(int*)list_get(lista,0);
                break;
            }
            
            
            default: {
                log_warning(logger, "Código de operación desconocido recibido: %d", cod_op);
               
                break;
            }
                
        }
    }
}

int mmu(int direccion_logica){
    int segmento;
    int desplazamiento;
    segment* 

    int tam_max_segment = config_get_int_value(config,"SEGMENT_MAX_SIZE");

    segmento = floor(direccion_logica/tam_max_segment);
    desplazamiento = direccion_logica % tam_max_segment;
    list_get(tabla_de_segmentos,segmento);


}


