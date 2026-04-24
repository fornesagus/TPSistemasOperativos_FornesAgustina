#include "cpu.h"
typedef enum {
    RECIBIR_PID
} module_process;

typedef struct 
{
    uint32_t PC;
    uint8_t AX;
    uint8_t BX;
    uint8_t CX;
    uint8_t DX;
    uint32_t EAX;
    uint32_t EBX:
    uint32_t ECX;
    uint32_t EDX;
    uint32_t SI;
    uint32_t DI;
}contexto;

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



int main(int argc, char* argv[]) {

    if(argc < 2){
        printf("Uso: ./cpu [config]\n");
        return EXIT_FAILURE;
    }
    //OBTENCION DE DATOS DEL CONFIG---------------------------------------
    t_log* logger = log_create("cpu.log", "CPU", 1, LOG_LEVEL_INFO);
    t_config* config = config_create(argv[1]);

    char* ip_memoria = config_get_string_value(config, "IP_MEMORIA");
    char* puerto_memoria = config_get_string_value(config, "PUERTO_MEMORIA");

    char* ip_kernel = config_get_string_value(config, "IP_KERNEL");
    char* puerto_kernel = config_get_string_value(config, "PUERTO_KERNEL");

    char* ip_memorystick = config_get_string_value(config, "IP_MEMORY_STICK");
    char* puerto_memorystick = config_get_string_value(config, "PUERTO_MEMORY_STICK");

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
    contexto* registros;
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