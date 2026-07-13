#include "cpu.h"

//VAR GLOBALES

t_config* config;
t_log* logger;
int id_cpu;
t_exec_context* g_contexto_ejecucion;// Contexto de ejecución global para el proceso actual.
uint32_t g_pid_actual; 
uint32_t best_pid; 
t_instruccion* g_instruccion_actual;
int g_interrupcion_flag;
int socket_conexion_kernel_memory;
int socket_conexion_kernel_scheduler;
bool pc_se_a_modificado_por_instruccion_jnz = false;
t_motivo_interrupcion motivo_de_interrupcion = 0;
bool hubo_syscall = false;
t_list* tabla_de_segmentos;
 void* valor_leido;
//para usar la variable global "lista_de_sticks"
sem_t sem_lista_de_sticks;
sem_t sem2;
int* base;
int* limite;
//======================
t_list* lista_de_sticks;
int index_de_stick;


int main(int argc, char* argv[]) {
    g_contexto_ejecucion = malloc(sizeof(t_exec_context));
    g_instruccion_actual = malloc(sizeof(t_instruccion));
    index_de_stick = 0;
    

    /* Inicializar campos para evitar accesos a basura */
    g_instruccion_actual->nombre = NULL;
    g_instruccion_actual->tokens = NULL;
    g_instruccion_actual->funcion = NULL;
    
    sem_init(&sem_lista_de_sticks,0,1);
    sem_init(&sem2,0,0);


    if(argc < 3){
        printf("Uso: ./cpu [config] [id_proceso]\n");
        return EXIT_FAILURE;
    }

    id_cpu = atoi(argv[2]);
    char nombre_cpu_log[32];
    snprintf(nombre_cpu_log, sizeof(nombre_cpu_log), "CPU-id[%d].log", id_cpu);

    logger = log_create(nombre_cpu_log, "CPU", 1, LOG_LEVEL_INFO);
    config = config_create(argv[1]);
    lista_de_sticks = list_create();

    pthread_t hilo_kernel_memory, hilo_kernel_scheduler;

    log_info(logger, "Iniciando CPU...");
    pthread_create(&hilo_kernel_memory, NULL, conexion_kernel_memory, NULL);
    // pthread_create(&hilo_memory_stick, NULL, conexion_memory_stick, NULL);
    pthread_create(&hilo_kernel_scheduler, NULL, conexion_kernel_scheduler, NULL);

    pthread_join(hilo_kernel_memory, NULL);
    // pthread_join(hilo_memory_stick, NULL);
    pthread_join(hilo_kernel_scheduler, NULL);

    return 0;

}





