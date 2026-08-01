
#include "ciclo_de_instruccion.h"

extern t_instruccion* g_instruccion_actual;
extern bool hubo_syscall;



void fetch () {
    uint32_t pc= g_contexto_ejecucion->PC;
    t_paquete* paquete = crear_paquete(OP_CPU_KM_INSTR_REQUEST, crear_buffer());
    agregar_a_paquete(paquete, &g_pid_actual, sizeof(uint32_t));
    agregar_a_paquete(paquete, &pc, sizeof(uint32_t));
    enviar_paquete(paquete, socket_conexion_kernel_memory);
    destruir_paquete(paquete);

    // “## PID: <PID> - FETCH - Program Counter: <PROGRAM_COUNTER>”
    log_info(logger,"## PID: %d- FETCH - Program Counter: %u", g_pid_actual, pc);
    

}

void decode () {
    if (g_instruccion_actual == NULL || g_instruccion_actual->nombre == NULL) {
        log_error(logger, "Decode error: instruccion actual no inicializada");
        
    }
    char* instruccionSTR = (char* )list_get(g_instruccion_actual->tokens,0);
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
    bool salir=false;

    if (hubo_syscall) {
        log_info(logger, "## Interrupcion por Syscall");

        if (!enviar_contexto_a_kernel_memory()) {
            log_error(logger, "No se pudo guardar el contexto del PID %u", g_pid_actual);
            hubo_syscall = false; //LIMPIAR syscall
            motivo_de_interrupcion = 0;
            list_destroy(g_instruccion_actual->tokens);
            sem_post(&sem_aceptar_dispatch);
            return;
        }

        if (motivo_de_interrupcion == INTERRUPT_QUANTUM) {
            motivo_de_interrupcion = 0;
        }

        bool es_exit = g_instruccion_actual->opcode == INSTRUCCION_EXIT;


        if (es_exit) {
            enviar_cod_op(socket_conexion_kernel_scheduler, OP_CPU_KS_EXIT_REQUEST);

             /*
             Si había un desalojo pendiente, se lo confirma al
             Scheduler, pero NO se vuelve a guardar el contexto:
             el contexto ya fue guardado por la syscall EXIT.
             */

            if(motivo_de_interrupcion != 0) {
                t_motivo_interrupcion motivo = motivo_de_interrupcion;

                devolver_motivo_interrupcion_a_ks(motivo);

                motivo_de_interrupcion = 0;
            }

            hubo_syscall = false;

            log_info(logger, "PC actualizado a: %d", g_contexto_ejecucion->PC);

            list_destroy(g_instruccion_actual->tokens);
            sem_post(&sem_aceptar_dispatch);

            return;
        }

        hubo_syscall = false;

        log_info(logger, "PC actualizado a: %d", g_contexto_ejecucion->PC);

        salir=true;
    }

    /*
     Si hubo una syscall, salir ya es true y el contexto
     no vuelve a guardarse.
     */

    if (motivo_de_interrupcion != 0) { //Evaluar motivo
        t_motivo_interrupcion motivo = motivo_de_interrupcion;

        log_info(logger, "## Interrupción recibida %d",motivo_de_interrupcion);

        if(!salir) {
            if (!enviar_contexto_a_kernel_memory()) { //Actualiza el contexto del proceso en Kernel Memory.
            log_error(logger, "No se pudo guardar el contexto del PID %u", g_pid_actual);
            motivo_de_interrupcion = 0;
            list_destroy(g_instruccion_actual->tokens);
            sem_post(&sem_aceptar_dispatch);
            return;
            }
        }
        

        devolver_motivo_interrupcion_a_ks(motivo);
        motivo_de_interrupcion = 0;

        salir=true;
    }

    if(salir){
        list_destroy(g_instruccion_actual->tokens); //Detiene el ciclo de instrucciones y deja la CPU esperando otro dispatch.
        sem_post(&sem_aceptar_dispatch);
        return;
    }

    list_destroy(g_instruccion_actual->tokens);
    fetch();
}