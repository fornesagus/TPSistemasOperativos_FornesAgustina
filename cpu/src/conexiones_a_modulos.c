#include "cpu.h"
#include "conexiones_a_modulos.h"

extern t_list* lista_de_sticks;
extern sem_t sem_lista_de_sticks;
extern int socket_conexion_kernel_memory;
extern int socket_conexion_kernel_scheduler;
extern int index_de_stick;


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

    //envio del id del cpu
    t_paquete* paquete = crear_paquete(OP_CPU_KM_CPU_ID_SEND,crear_buffer());
    agregar_a_paquete(paquete,&id_cpu,sizeof(int));
    enviar_paquete(paquete,socket_conexion_kernel_memory);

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
                //revisar. Usar list_get()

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
                actualizarPC();//PC+1; ACTUALIZAR PC
                
                break;
                
            }
            case OP_KM_CPU_INSTR_REQUEST_RESP :{
                //ACA ME LLEGA EL STRING DE LA INSTRUCCION EJ; "SET AX 6"
                t_list* valores_paquete= recibir_paquete(socket_conexion_kernel_memory);
                g_instruccion_actual->nombre=(char*)list_get(valores_paquete,0);
                log_info(logger, "Instruccion recibida desde Kernel Memory: %s", g_instruccion_actual->nombre);

                g_instruccion_actual->tokens = separarEnTokens(g_instruccion_actual->nombre);
                list_destroy(valores_paquete);
                decode();
               
                //“## PID: <PID> - Ejecutando: <INSTRUCCION> - <PARAMETROS>”
                log_info(logger, "## PID: <%d> - Ejecutando: <%s>", g_pid_actual, g_instruccion_actual->nombre);
                execute();   
                
                check_interrupt(); //SI NO HAY INTERRUPCION SE EJECUTA FETCH NUEVAMENTE CON EL PC NUEVO
                //SI HAY INTERRUPCION NO SE REALIZA FETCH
                //VIENE OTRO PROCESO              
               break;
            }    
            case OP_CPU_KM_STICKS_REQUEST_RESP :{ //paquete = [IP|PUERTO|TAMANIO|BASE] es info de un stick nuevo puntual
                
                t_list* recibido = recibir_paquete(socket_conexion_kernel_memory);
                info_server* stick_nuevo = malloc(sizeof(info_server));
                stick_nuevo->ip = *(int* )list_get(recibido,0);
                stick_nuevo->puerto = *(int* )list_get(recibido,1);
                stick_nuevo->tamanio = *(int* )list_get(recibido,2);
                stick_nuevo->base = *(int* )list_get(recibido,3);
                stick_nuevo->index = index_de_stick; //posicion dentro de la lista

                list_add(lista_de_sticks,stick_nuevo);
                //se inicializan los sockets de cada stick para estar aptos ante peticiones a los mismos
                hilo_por_cada_stick(lista_de_sticks);
                index_de_stick++;
                break;
            }
            default:{
                log_warning(logger, "Código de operación desconocido recibido: %d", cod_op);
                break;
            }
                
        }



    }
    

}


void* conectar_servidor_stick(void* arg){ //inicializar y poner en condiciones al sokcet 
    
    
    int indice = *(int* )arg;
    info_server* stick_actual = (info_server* )list_get(lista_de_sticks, indice);
    char* ip = malloc(sizeof(stick_actual->ip));
    snprintf(ip,sizeof(stick_actual->ip),"%d",stick_actual->ip); // inicializamos ip
    char* puerto = malloc(sizeof(stick_actual->puerto));
    snprintf(puerto,sizeof(stick_actual->puerto),"%d",stick_actual->puerto); // inicializamos puerto
    int socket = crear_conexion(ip,puerto,logger);
    if(socket == -1){
        log_error(logger, "No se pudo conectar a SOCKET ");
        free(ip);
        free(puerto);
        return NULL;
        
        
        
    }
    log_info(logger,"=======SE CONECTO EL STICK: %d de tamanio: %d =========", stick_actual->index, stick_actual->tamanio);
    stick_actual->socket = socket;
    stick_actual->activo = true;
    free(ip);
    free(puerto);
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

    //envio del id del cpu
    t_paquete* paquete = crear_paquete(OP_CPU_KS_CPU_ID_SEND,crear_buffer());
    agregar_a_paquete(paquete,&id_cpu,sizeof(int));
    enviar_paquete(paquete,socket_conexion_kernel_scheduler);

    int pid_actual;//variable necesaria para manejar en caso de que se pida contexto, sucedda interrupcion, se cambie de procesos, llega contexto viejo.
    while (1) {
        int cod_op = recibir_cod_op(socket_conexion);
        if (cod_op <= 0) { 
            log_error(logger, "El servidor (kernel_scheduler) se ha desconectado o ha ocurrido un error al recibir la operación.");
            close(socket_conexion);

            return NULL;
        }

        switch (cod_op) {
            case OP_KS_CPU_DISPATCH: { //
                t_list* valores = recibir_paquete(socket_conexion);

                pid_actual = *(int*)list_get(valores, 0);
                g_pid_actual = (uint32_t) pid_actual;

                log_info(logger, "PID a ejecutar: %d", pid_actual);

                t_paquete* request = crear_paquete(OP_CPU_KM_CONTEXT_REQUEST, crear_buffer());
                agregar_a_paquete(request, &g_pid_actual, sizeof(int));
                enviar_paquete(request, socket_conexion_kernel_memory); //avisamos a kernel memory que el cpu necesita el contexto de ejecución del proceso.
                list_destroy_and_destroy_elements(valores, free);
                destruir_paquete(request);
                break;
            }
            case OP_KS_CPU_INTERRUPT_QUANTUM: {
                motivo_de_interrupcion = INTERRUPT_QUANTUM;
                break;
            }
            case OP_KS_CPU_INTERRUPT_PREEMTION: {
                t_list* lista = recibir_paquete(socket_conexion_kernel_scheduler);
                best_pid = *(int*)list_get(lista, 0);
                motivo_de_interrupcion = INTERRUPT_PREEMTION;
                list_destroy(lista);
                break;
            }
            case OP_KS_CPU_INTERRUPT_COMPACTATION: {
                motivo_de_interrupcion = INTERRUPT_COMPACTATION;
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

void devolver_motivo_interrupcion_a_ks(int motivo_de_interrupcion){
    switch (motivo_de_interrupcion)
    {
    case INTERRUPT_QUANTUM:{
        t_paquete* paquete = crear_paquete(OP_CPU_KS_INTERRUPT_QUANTUM,crear_buffer());
        agregar_a_paquete(paquete,&g_pid_actual,sizeof(uint32_t));
        enviar_paquete(paquete,socket_conexion_kernel_scheduler);
        destruir_paquete(paquete);
        break;
    }
    case INTERRUPT_PREEMTION:{
        t_paquete* paquete = crear_paquete(OP_CPU_KS_INTERRUPT_PREEMTION,crear_buffer());
        agregar_a_paquete(paquete,&g_pid_actual,sizeof(uint32_t));
        agregar_a_paquete(paquete,&best_pid,sizeof(uint32_t));
        enviar_paquete(paquete,socket_conexion_kernel_scheduler);
        destruir_paquete(paquete);
        break;
    }
    case INTERRUPT_COMPACTATION:{
        t_paquete* paquete = crear_paquete(OP_CPU_KS_INTERRUPT_COMPACTATION,crear_buffer());
        agregar_a_paquete(paquete,&g_pid_actual,sizeof(uint32_t));
        enviar_paquete(paquete,socket_conexion_kernel_scheduler);
        destruir_paquete(paquete);
        break;
    }
    default:
        break;
    }
}