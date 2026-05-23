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


uint8_t memeoriaCheckpoint2[1024];

void* conexion_kernel_memory (void* args);
void* conexion_memory_stick (void* args);
void* conexion_kernel_scheduler (void* args);
int enviar_contexto_a_kernel_memory();
void actualizar_contexto_ejecucion(t_list* valores);
void* ejecutar_ciclo_intruccion(void* args);
void fetch ();
void decode ();
void execute();
void check_interrupt();
int instruccion_a_codigo(char* instruccion);
void fn_instruccion_NOOP(t_instruccion* instruccion);
void fn_instruccion_SET(t_instruccion* instruccion);
void fn_instruccion_SUM(t_instruccion* instruccion);
void fn_instruccion_SUB(t_instruccion* instruccion);
void fn_instruccion_JNZ(t_instruccion* instruccion);
void fn_instruccion_COPY_MEM(t_instruccion* instruccion);
void fn_instruccion_MOVE_IN(t_instruccion* instruccion);
void fn_instruccion_MOVE_OUT(t_instruccion* instruccion);
void fn_SYCALL(t_instruccion* instruccion);
t_list* separarEnTokens (char* palabra);
uint8_t* registro_16bits_involucrado(char*registro);
uint32_t* registro_32bits_involucrado(char*registro);
sycall_registro convertir_registro_a_enum(char* registro);
void actualizarPC();
void* recibir_interrupcion(void* args);
void devolver_motivo_interrupcion_a_ks();

int main(int argc, char* argv[]) {
    g_contexto_ejecucion = malloc(sizeof(t_exec_context));
    g_instruccion_actual = malloc(sizeof(t_instruccion));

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
        if (cod_op <= 0) { 
            log_error(logger, "El servidor (kernel_Memory) se ha desconectado o ha ocurrido un error al recibir la operación.");
            close(socket_conexion);

            return NULL;
        }

        switch (cod_op) {
            
            case OP_KM_CPU_CONTEXT_REQUEST_RESP: {
                //ME LLEGA EL CONTEXTO DE PROCESO (TODOS LOS REGISTROS) 
                log_info(logger, "Contexto de ejecución recibido desde Kernel Memory");
                t_list* valores = recibir_paquete(socket_conexion_kernel_memory);
                uint32_t pid = *(int*)list_get(valores, 0);
                t_exec_context* contexto_recibido = deserializar_t_exec_context(list_get(valores, 1));
                if (pid != g_pid_actual) {
                    log_warning(logger, "El PID recibido en la respuesta de contexto no coincide con el PID actual. Se ignorará esta respuesta.");
                    list_destroy_and_destroy_elements(valores, free);
                    break;
                }
                g_pid_actual = pid;
                list_remove_and_destroy_element(valores,0,free); //para quitar el pid de la lista de valores y quedarnos solo con los registros.
                actualizar_contexto_ejecucion(valores); //actualiza el contexto de ejecución global con los registros recibidos de kernel memory.
                list_destroy_and_destroy_elements(valores, free);
                fetch();
                //damos paso a ejecutar ciclo de instruccion.// con un semaforo.
                break;
                
            }
            case OP_CPU_KM_INSTR_REQUEST_RESP :{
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
               
            }    
            default:
                log_warning(logger, "Código de operación desconocido recibido: %d", cod_op);
                break;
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
                list_destroy_and_destroy_elements(valores, free);

                t_paquete* request = crear_paquete(OP_CPU_KM_CONTEXT_REQUEST, crear_buffer());
                agregar_a_paquete(request, &pid_actual, sizeof(int));
                enviar_paquete(request, socket_conexion_kernel_memory); //avisamos a kernel memory que el cpu necesita el contexto de ejecución del proceso.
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
    return 1;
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

    //wait(sem2) //nos habilita cunado KM nos envia la instruccion.
    decode();
    //“## PID: <PID> - Ejecutando: <INSTRUCCION> - <PARAMETROS>”
    log_info(logger, "## PID: <%d> - Ejecutando: <%s> - <>", g_pid_actual, g_instruccion_actual->nombre);
    execute();

    check_interrupt();
    return NULL;
}

void fetch () {
    uint32_t pc= g_contexto_ejecucion->PC;
    t_paquete* paquete = crear_paquete(OP_CPU_KM_INSTR_REQUEST, crear_buffer());
    agregar_a_paquete(paquete, &g_pid_actual, sizeof(uint32_t));
    agregar_a_paquete(paquete, &pc, sizeof(uint32_t));
    enviar_paquete(paquete, socket_conexion_kernel_memory);
    destruir_paquete(paquete);

    // “## PID: <PID> - FETCH - Program Counter: <PROGRAM_COUNTER>”
    log_info(logger,"## PID: <%d> - FETCH - Program Counter: <%u>", g_pid_actual, pc);
    

}

void decode () {
    if (g_instruccion_actual == NULL || g_instruccion_actual->nombre == NULL) {
        log_error(logger, "Decode error: instruccion actual no inicializada");
        
    }
    char* instruccionSTR = list_get(g_instruccion_actual->tokens,0);
    int codigo_instruccion = instruccion_a_codigo(instruccionSTR); 
                                                                         // SET -> *AX* *6*
    g_instruccion_actual->opcode = codigo_instruccion;
    g_instruccion_actual->funcion = NULL;

    switch (codigo_instruccion) {
        case INSTRUCCION_NOOP:
            g_instruccion_actual->funcion = fn_instruccion_NOOP;
            break;
        case INSTRUCCION_SET:
            g_instruccion_actual->funcion = fn_instruccion_SET;
            log_info(logger, "Decode: SET");
            break;
        case INSTRUCCION_MOV_IN:
            g_instruccion_actual->funcion = fn_instruccion_MOVE_IN;
            log_info(logger, "Decode: MOV_IN");
            break;
        case INSTRUCCION_MOV_OUT:
            g_instruccion_actual->funcion = fn_instruccion_MOVE_OUT;
            log_info(logger, "Decode: MOV_OUT");
            break;
        case INSTRUCCION_SUM:
            g_instruccion_actual->funcion = fn_instruccion_SUM;
            log_info(logger, "Decode: SUM");
            break;
        case INSTRUCCION_SUB:
            g_instruccion_actual->funcion = fn_instruccion_SUB;
            log_info(logger, "Decode: SUB");
            break;
        case INSTRUCCION_JNZ:
            g_instruccion_actual->funcion = fn_instruccion_JNZ;
            log_info(logger, "Decode: JNZ");
            break;
        case INSTRUCCION_COPY_MEM:
            g_instruccion_actual->funcion = fn_instruccion_COPY_MEM;
            log_info(logger, "Decode: COPY_MEM");
            break;
        case INSTRUCCION_MUTEX_CREATE:
            g_instruccion_actual->funcion = fn_SYCALL;
            log_info(logger, "Decode: MUTEX_CREATE");
            break;
        case INSTRUCCION_MUTEX_LOCK:
            g_instruccion_actual->funcion = fn_SYCALL;
            log_info(logger, "Decode: MUTEX_LOCK");
            break;
        case INSTRUCCION_MUTEX_UNLOCK:
            g_instruccion_actual->funcion = fn_SYCALL;
            log_info(logger, "Decode: MUTEX_UNLOCK");
            break;
        case INSTRUCCION_MEM_ALLOC:
            g_instruccion_actual->funcion = fn_SYCALL;
            log_info(logger, "Decode: MEM_ALLOC");
            break;
        case INSTRUCCION_MEM_FREE:
            g_instruccion_actual->funcion = fn_SYCALL;
            log_info(logger, "Decode: MEM_FREE");
            break;
        case INSTRUCCION_SLEEP:
            g_instruccion_actual->funcion = fn_SYCALL;
            log_info(logger, "Decode: SLEEP");
            break;
        case INSTRUCCION_STDOUT:
            g_instruccion_actual->funcion = fn_SYCALL;
            log_info(logger, "Decode: STDOUT");
            break;
        case INSTRUCCION_STDIN:
            g_instruccion_actual->funcion = fn_SYCALL;
            log_info(logger, "Decode: STDIN");
            break;
        case INSTRUCCION_INIT_PROC:
            g_instruccion_actual->funcion = fn_SYCALL;
            log_info(logger, "Decode: INIT_PROC");
            break;
        case INSTRUCCION_EXIT:
            g_instruccion_actual->funcion = fn_SYCALL;
            log_info(logger, "Decode: EXIT");
            break;
        default:
            log_warning(logger, "Decode: instruccion desconocida '%s'", g_instruccion_actual->nombre);
            codigo_instruccion = -1;
            break;
    }
    
}

void execute() {
    if(g_instruccion_actual->funcion != NULL){
    g_instruccion_actual->funcion(g_instruccion_actual);
    }
    else log_info(logger, "ERROR DE EJECUCION DE LA INSTRUCCION");

}

void check_interrupt() {

    if(motivo_de_interrupcion >= 0) { //HAY INTERRUPCION
        log_info(logger, "## Interrupción recibida");
        // COPIAR Y ENVIAR TODOS LOS REGISTROS ACTUALIZADOS --> KERNEL MEMORY
        enviar_contexto_a_kernel_memory();
        // ENVIAR PID & MOTIVO DE LA INTERRUPCION --> KERNEL SHCEDULER
        devolver_motivo_interrupcion_a_ks();
        //CORTAR FLUJO
        list_destroy(g_instruccion_actual->tokens);
        motivo_de_interrupcion = -1; //RESETEAMOS EL FLAG DE INTERRUPCION


    }
    else{ //NO HAY INTERRUPCIONES 
        //PROCEDEMOS A HACER FETCH
        list_destroy(g_instruccion_actual->tokens);
        fetch();
    }

}

int instruccion_a_codigo(char* instruccion) {
    
    // La primera palabra es el opcode, el resto se parsea en decode o execute.
    int resultado;
    if (strcmp(instruccion, "NOOP") == 0) {
        resultado = INSTRUCCION_NOOP;
    } else if (strcmp(instruccion, "SET") == 0) {
        resultado = INSTRUCCION_SET;
    } else if (strcmp(instruccion, "MOV_IN") == 0) {
        resultado = INSTRUCCION_MOV_IN;
    } else if (strcmp(instruccion, "MOV_OUT") == 0) {
        resultado = INSTRUCCION_MOV_OUT;
    } else if (strcmp(instruccion, "SUM") == 0) {
        resultado = INSTRUCCION_SUM;
    } else if (strcmp(instruccion, "SUB") == 0) {
        resultado = INSTRUCCION_SUB;
    } else if (strcmp(instruccion, "JNZ") == 0) {
        resultado = INSTRUCCION_JNZ;
    } else if (strcmp(instruccion, "COPY_MEM") == 0) {
        resultado = INSTRUCCION_COPY_MEM;
    } else if (strcmp(instruccion, "MUTEX_CREATE") == 0) {
        resultado = INSTRUCCION_MUTEX_CREATE;
    } else if (strcmp(instruccion, "MUTEX_LOCK") == 0) {
        resultado = INSTRUCCION_MUTEX_LOCK;
    } else if (strcmp(instruccion, "MUTEX_UNLOCK") == 0) {
        resultado = INSTRUCCION_MUTEX_UNLOCK;
    } else if (strcmp(instruccion, "MEM_ALLOC") == 0) {
        resultado = INSTRUCCION_MEM_ALLOC;
    } else if (strcmp(instruccion, "MEM_FREE") == 0) {
        resultado = INSTRUCCION_MEM_FREE;
    } else if (strcmp(instruccion, "SLEEP") == 0) {
        resultado = INSTRUCCION_SLEEP;
    } else if (strcmp(instruccion, "STDOUT") == 0) {
        resultado = INSTRUCCION_STDOUT;
    } else if (strcmp(instruccion, "STDIN") == 0) {
        resultado = INSTRUCCION_STDIN;
    } else if (strcmp(instruccion, "INIT_PROC") == 0) {
        resultado = INSTRUCCION_INIT_PROC;
    } else if (strcmp(instruccion, "EXIT") == 0) {
        resultado = INSTRUCCION_EXIT;
    }
    return -1;
    
}
//==========================================================
//===============FUNCIONES DE EJECUCION=====================
//==========================================================
void fn_instruccion_NOOP(t_instruccion* instruccion) {
    // No hace nada
}

void fn_instruccion_SET(t_instruccion* instruccion) {

    char* registroInvolucrado = list_get(instruccion->tokens,1);
    uint8_t* registro = registro_16bits_involucrado(registroInvolucrado); //RETORNA UN PUNTERO PARA MODIFICAR EL VALOR DEL MISMO YA SEA AX,BX... etc
    int valor = *(int*)list_get(instruccion->tokens, 2);
    *registro = valor; //ACTUALIZAMOS EL VALOR DEL REGISTRO EN CUESTION
    registro = NULL;
    
}
void fn_instruccion_SUM(t_instruccion* instruccion){
    char* registroInvolucradoA = list_get(instruccion->tokens,1);
    char* registroInvolucradoB = list_get(instruccion->tokens,2);
    uint8_t* registroA = registro_16bits_involucrado(registroInvolucradoA);
    uint8_t* registroB = registro_16bits_involucrado(registroInvolucradoB);

    *registroB = *registroB + *registroA;
    registroA = NULL;
    registroB = NULL;
}

void fn_instruccion_SUB(t_instruccion* instruccion){
    char* registroInvolucradoA = list_get(instruccion->tokens,1);
    char* registroInvolucradoB = list_get(instruccion->tokens,2);
    uint8_t* registroA = registro_16bits_involucrado(registroInvolucradoA);
    uint8_t* registroB = registro_16bits_involucrado(registroInvolucradoB);

    *registroB = *registroA - *registroB;
    registroA = NULL;
    registroB = NULL;
}



void fn_instruccion_JNZ(t_instruccion* instruccion){
    char* registroInvolucrado = list_get(instruccion->tokens,1);
    int valor = *(int*)list_get(instruccion->tokens,2);
    uint8_t* registro = registro_16bits_involucrado(registroInvolucrado);
    uint32_t* programCounter = registro_32bits_involucrado("PC");

    if(*registro != 0){
        *programCounter = valor;
        pc_se_a_modificado_por_instruccion_jnz = true;
    }
    registro = NULL;
    programCounter = NULL;
}

void fn_instruccion_COPY_MEM(t_instruccion* instruccion){
    char* registroInvolucrado = list_get(instruccion->tokens,1);
    uint8_t* registro = registro_16bits_involucrado(registroInvolucrado);
    uint32_t* registroSI = registro_32bits_involucrado("SI");
    uint32_t* registroDI = registro_32bits_involucrado("DI");

    //NO HAY TRADUCCION DE DIRECCION LOGICA
    //=======STEPS==============
    //1) SI -> traducir direccion a dir,fisica
    //2) pararnos ahi y copiar n bytes que numericamente se encuentra en registroInvolucrado
    //3) una vez copiado en una variable auxiliar
    //4) DI -> traducir direccion a dir.fisica
    //5) nos paramos en esa direccion y pegamos lo que hayamos copiado en "auxiliar"
    void* aux = malloc(*registro);
    memcpy(aux,memeoriaCheckpoint2 + (*registroSI),(*registro));
    memcpy(memeoriaCheckpoint2 + *registroDI,aux,(*registro));
    free(aux);
}

void fn_instruccion_MOVE_IN(t_instruccion* instruccion){
    char* registroInvolucrado = list_get(instruccion->tokens,1);
    uint8_t* registro = registro_16bits_involucrado(registroInvolucrado);
    uint32_t* registroSI = registro_32bits_involucrado("SI");

    memcpy(registro, memeoriaCheckpoint2 + (*registroSI), sizeof(uint8_t));

    registro = NULL;
    registroSI = NULL;

}

void fn_instruccion_MOVE_OUT(t_instruccion* instruccion){
    char* registroInvolucrado = list_get(instruccion->tokens,1);
    uint8_t* registro = registro_16bits_involucrado(registroInvolucrado);
    uint32_t* registroDI = registro_32bits_involucrado("DI");

    memcpy(memeoriaCheckpoint2 + (*registroDI), registro , sizeof(uint8_t));

    registro = NULL;
    registroDI = NULL;

}

//====================SYCALL=============================
//=======================================================

void fn_SYCALL(t_instruccion* instruccion){

    switch (instruccion->opcode)
    {
    case INSTRUCCION_MUTEX_CREATE:{
        t_paquete* paquete = crear_paquete(OP_CPU_KS_MUTEX_CREATE_REQUEST,crear_buffer());
        agregar_a_paquete(paquete,&(instruccion->opcode),sizeof(int));
        char* parametro = list_get(instruccion->tokens,1);
        int tamParametro = strlen(parametro)+1;
        agregar_a_paquete(paquete,parametro,tamParametro);
        enviar_paquete(paquete,socket_conexion_kernel_scheduler);
        destruir_paquete(paquete);
        break;}
    case INSTRUCCION_MUTEX_LOCK:{
        t_paquete* paquete = crear_paquete(OP_CPU_KS_MUTEX_LOCK_REQUEST,crear_buffer());
        agregar_a_paquete(paquete,&(instruccion->opcode),sizeof(int));
        char* parametro = list_get(instruccion->tokens,1);
        int tamParametro = strlen(parametro)+1;
        agregar_a_paquete(paquete,parametro,tamParametro);
        enviar_paquete(paquete,socket_conexion_kernel_scheduler);
        destruir_paquete(paquete);
        break;}
    case INSTRUCCION_MUTEX_UNLOCK:{
        t_paquete* paquete = crear_paquete(OP_CPU_KS_MUTEX_UNLOCK_REQUEST,crear_buffer());
        agregar_a_paquete(paquete,&(instruccion->opcode),sizeof(int));
        char* parametro = list_get(instruccion->tokens,1);
        int tamParametro = strlen(parametro)+1;
        agregar_a_paquete(paquete,parametro,tamParametro);
        enviar_paquete(paquete,socket_conexion_kernel_scheduler);
        destruir_paquete(paquete);
        break;}
    case INSTRUCCION_MEM_ALLOC:{
        t_paquete* paquete = crear_paquete(OP_CPU_KS_MEM_ALLOC_REQUEST,crear_buffer());
        agregar_a_paquete(paquete,&(instruccion->opcode),sizeof(int));
        int parametroA = *(int*)list_get(instruccion->tokens,1);
        int parametroB = *(int*)list_get(instruccion->tokens,2);

        agregar_a_paquete(paquete,&parametroA,sizeof(int));
        agregar_a_paquete(paquete,&parametroB,sizeof(int));
        enviar_paquete(paquete,socket_conexion_kernel_scheduler);
        destruir_paquete(paquete);
        break;}
    case INSTRUCCION_MEM_FREE:{
        t_paquete* paquete = crear_paquete(OP_CPU_KS_MEM_FREE_REQUEST,crear_buffer());
        agregar_a_paquete(paquete,&(instruccion->opcode),sizeof(int));
        int parametro = *(int*)list_get(instruccion->tokens,1);

        agregar_a_paquete(paquete,&parametro,sizeof(int));
        enviar_paquete(paquete,socket_conexion_kernel_scheduler);
        destruir_paquete(paquete);
        break;}
    case INSTRUCCION_SLEEP:{
        t_paquete* paquete = crear_paquete(OP_CPU_KS_SLEEP_REQUEST,crear_buffer());
        agregar_a_paquete(paquete,&(instruccion->opcode),sizeof(int));
        int parametro = *(int*)list_get(instruccion->tokens,1);

        agregar_a_paquete(paquete,&parametro,sizeof(int));
        enviar_paquete(paquete,socket_conexion_kernel_scheduler);
        destruir_paquete(paquete);
        break;}
    case INSTRUCCION_STDOUT:{
        t_paquete* paquete = crear_paquete(OP_CPU_KS_STDOUT_REQUEST,crear_buffer());
        agregar_a_paquete(paquete,&(instruccion->opcode),sizeof(int));
        char* regA = list_get(instruccion->tokens,1);
        char* regB = list_get(instruccion->tokens,2);
        sycall_registro registroA = convertir_registro_a_enum(regA);
        sycall_registro registroB = convertir_registro_a_enum(regB);

        agregar_a_paquete(paquete,&registroA,sizeof(sycall_registro));
        agregar_a_paquete(paquete,&registroB,sizeof(sycall_registro));
        enviar_paquete(paquete,socket_conexion_kernel_scheduler);
        destruir_paquete(paquete);
        break;}
    case INSTRUCCION_STDIN:{
        t_paquete* paquete = crear_paquete(OP_CPU_KS_STDIN_REQUEST,crear_buffer());
        agregar_a_paquete(paquete,&(instruccion->opcode),sizeof(int));
        char* regA = list_get(instruccion->tokens,1);
        char* regB = list_get(instruccion->tokens,2);
        sycall_registro registroA = convertir_registro_a_enum(regA);
        sycall_registro registroB = convertir_registro_a_enum(regB);

        agregar_a_paquete(paquete,&registroA,sizeof(sycall_registro));
        agregar_a_paquete(paquete,&registroB,sizeof(sycall_registro));
        enviar_paquete(paquete,socket_conexion_kernel_scheduler);
        destruir_paquete(paquete);
        break;}
    case INSTRUCCION_INIT_PROC:{
        t_paquete* paquete = crear_paquete(OP_CPU_KS_INIT_PROC_REQUEST,crear_buffer());
        agregar_a_paquete(paquete,&(instruccion->opcode),sizeof(int));
        char* nombre_del_archivo_de_instrucciones = list_get(instruccion->tokens,1);
        int tam = strlen(nombre_del_archivo_de_instrucciones)+1;

        int prioridad = *(int*)list_get(instruccion->tokens,2);

        agregar_a_paquete(paquete,nombre_del_archivo_de_instrucciones,tam);
        agregar_a_paquete(paquete,&prioridad,sizeof(int));
        enviar_paquete(paquete,socket_conexion_kernel_scheduler);
        destruir_paquete(paquete);
        break;}
    case INSTRUCCION_EXIT:{
        t_paquete* paquete = crear_paquete(OP_CPU_KS_EXIT_REQUEST,crear_buffer());
        agregar_a_paquete(paquete,&(instruccion->opcode),sizeof(int));
        enviar_paquete(paquete,socket_conexion_kernel_scheduler);
        destruir_paquete(paquete);
        break;}

    
    default:
        log_error(logger,"ERROR CON SYCALL");
        break;
    }
}

//=======================================================




t_list* separarEnTokens (char* palabra){
    t_list* lista = list_create();
    char* sentinela = strtok(palabra, " ");

    while(sentinela != NULL){
        list_add(lista, sentinela);
        sentinela = strtok(NULL, " ");
    }
    return lista;
}

uint8_t* registro_16bits_involucrado(char*registro){
    uint8_t* registroApuntado;
    if(strcmp(registro, "AX")==0){
        registroApuntado = &(g_contexto_ejecucion->AX);
        return registroApuntado;
    }
    else if(strcmp(registro, "BX")==0){
        registroApuntado = &(g_contexto_ejecucion->BX);
        return registroApuntado;
    }
    else if(strcmp(registro, "CX")==0){
        registroApuntado = &(g_contexto_ejecucion->CX);
        return registroApuntado;
    }
    else if(strcmp(registro, "DX")==0){
        registroApuntado = &(g_contexto_ejecucion->DX);
        return registroApuntado;
    }
    else {
        log_error(logger,"No se reconocio el registro de 16bits");
        return NULL;
    }
}

uint32_t* registro_32bits_involucrado(char*registro){
    uint32_t* registroApuntado;
    if(strcmp(registro, "EAX")==0){
        registroApuntado = &(g_contexto_ejecucion->EAX);
        return registroApuntado;
    }
    else if(strcmp(registro, "EBX")==0){
        registroApuntado = &(g_contexto_ejecucion->EBX);
        return registroApuntado;
    }
    else if(strcmp(registro, "ECX")==0){
        registroApuntado = &(g_contexto_ejecucion->ECX);
        return registroApuntado;
    }
    else if(strcmp(registro, "EDX")==0){
        registroApuntado = &(g_contexto_ejecucion->EDX);
        return registroApuntado;
    }
    else if(strcmp(registro, "PC")==0){
        registroApuntado = &(g_contexto_ejecucion->PC);
        return registroApuntado;
    }
    else if(strcmp(registro, "SI")==0){
        registroApuntado = &(g_contexto_ejecucion->SI);
        return registroApuntado;
    }
    else if(strcmp(registro, "DI")==0){
        registroApuntado = &(g_contexto_ejecucion->DI);
        return registroApuntado;
    }
    else {
        log_error(logger,"no se reconocio el registro de 32bits");
        return NULL;
    }
}

sycall_registro convertir_registro_a_enum(char* registro){
    if(strcmp(registro,"AX")==0){
        return reg_AX;
    }
    else if(strcmp(registro,"BX")==0){
        return reg_BX;
    }
    else if(strcmp(registro,"CX")==0){
        return reg_CX;
    }
    else if(strcmp(registro,"DX")==0){
        return reg_DX;
    }
    else if(strcmp(registro,"EAX")==0){
        return reg_EAX;
    }
    else if(strcmp(registro,"EBX")==0){
        return reg_EBX;
    }
    else if(strcmp(registro,"ECX")==0){
        return reg_ECX;
    }
    else if(strcmp(registro,"EDX")==0){
        return reg_EDX;
    }else {
        log_error(logger,"NO SE RECONOCIO EL REGISTRO");
        return -1;
        
    }
}

void actualizarPC(){
    if(pc_se_a_modificado_por_instruccion_jnz == false){
        g_contexto_ejecucion->PC++;
    }
    //SI EJECUTO UNA INSTRUCCION JNZ RESETEAMOS EL FLAG NUEVAMENTE DE TRUE -> FALSE
    else pc_se_a_modificado_por_instruccion_jnz = false;
    
}

void devolver_motivo_interrupcion_a_ks(){
    t_paquete* paquete = crear_paquete(OP_KS_CPU_INTERRUPT_CLOCK, crear_buffer());
    agregar_a_paquete(paquete,&g_pid_actual,sizeof(uint32_t));
    agregar_a_paquete(paquete, &motivo_de_interrupcion,sizeof(t_motivo_interrupcion));
    enviar_paquete(paquete, socket_conexion_kernel_scheduler);
    destruir_paquete(paquete);
}



t_exec_context* deserializar_t_exec_context (void* stream) {
    t_exec_context* registros = malloc(sizeof(t_exec_context));
    memcpy(&registros->PC, stream, sizeof(uint32_t));
    memcpy(&registros->AX, stream + sizeof(uint32_t), sizeof(uint8_t));
    memcpy(&registros->BX, stream + sizeof(uint32_t) + sizeof(uint8_t), sizeof(uint8_t));
    memcpy(&registros->CX, stream + sizeof(uint32_t) + 2*sizeof(uint8_t), sizeof(uint8_t));
    memcpy(&registros->DX, stream + sizeof(uint32_t) + 3*sizeof(uint8_t), sizeof(uint8_t));
    memcpy(&registros->EAX, stream + sizeof(uint32_t) + 4*sizeof(uint8_t), sizeof(uint32_t));
    memcpy(&registros->EBX, stream + sizeof(uint32_t)*2 + 4*sizeof(uint8_t), sizeof(uint32_t));
    memcpy(&registros->ECX, stream + sizeof(uint32_t)*3 + 4*sizeof(uint8_t), sizeof(uint32_t));
    memcpy(&registros->EDX, stream + sizeof(uint32_t)*4 + 4*sizeof(uint8_t), sizeof(uint32_t));
    memcpy(&registros->SI, stream + sizeof(uint32_t)*5 + 4*sizeof(uint8_t), sizeof(uint32_t));
    memcpy(&registros->DI, stream + sizeof(uint32_t)*6 + 4*sizeof(uint8_t), sizeof(uint32_t));

    return registros;

}