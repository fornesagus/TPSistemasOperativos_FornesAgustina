#include "sycall_cpu.h"

//====================SYCALL=============================
//=======================================================

void fn_SYCALL(t_instruccion *instruccion)
{

    switch (instruccion->opcode)
    {

    case INSTRUCCION_MUTEX_CREATE:
    {
        log_info(logger, "#SYCALL POR MUTEX_CREATE#");
        t_paquete *paquete = crear_paquete(OP_CPU_KS_MUTEX_CREATE_REQUEST, crear_buffer());
        char *parametro = (char *)list_get(instruccion->tokens, 1);
        int tamParametro = strlen(parametro) + 1;

        agregar_a_paquete(paquete, parametro, tamParametro);

        enviar_paquete(paquete, socket_conexion_kernel_scheduler);
        destruir_paquete(paquete);
        break;
    }
    case INSTRUCCION_MUTEX_LOCK:
    {
        log_info(logger, "#SYCALL POR MUTEX LOCK#");
        t_paquete *paquete = crear_paquete(OP_CPU_KS_MUTEX_LOCK_REQUEST, crear_buffer());
        char *parametro = (char *)list_get(instruccion->tokens, 1);
        int tamParametro = strlen(parametro) + 1;

        agregar_a_paquete(paquete, parametro, tamParametro);

        enviar_paquete(paquete, socket_conexion_kernel_scheduler);
        destruir_paquete(paquete);
        break;
    }
    case INSTRUCCION_MUTEX_UNLOCK:
    {
        log_info(logger, "#SYCALL POR MUTEX_UNLOCK#");
        t_paquete *paquete = crear_paquete(OP_CPU_KS_MUTEX_UNLOCK_REQUEST, crear_buffer());
        char *parametro = (char *)list_get(instruccion->tokens, 1);
        int tamParametro = strlen(parametro) + 1;

        agregar_a_paquete(paquete, parametro, tamParametro);

        enviar_paquete(paquete, socket_conexion_kernel_scheduler);
        destruir_paquete(paquete);
        break;
    }
    case INSTRUCCION_MEM_ALLOC:
    {
        log_info(logger, "#SYCALL POR MEM_ALLOC#");

        int id_segmento = atoi((char *)list_get(instruccion->tokens, 1));
        int tamanio_segmento = atoi((char *)list_get(instruccion->tokens, 2));

        t_paquete *paquete = crear_paquete(OP_CPU_KS_MEM_ALLOC_REQUEST, crear_buffer());
        agregar_a_paquete(paquete, &id_segmento, sizeof(int));
        agregar_a_paquete(paquete, &tamanio_segmento, sizeof(int));

        enviar_paquete(paquete, socket_conexion_kernel_scheduler);
        destruir_paquete(paquete);

        break;
    }
    case INSTRUCCION_MEM_FREE:
    {
        log_info(logger, "#SYCALL POR MEM_FREE#");
        t_paquete *paquete = crear_paquete(OP_CPU_KS_MEM_FREE_REQUEST, crear_buffer());
        int parametro = atoi((char *)list_get(instruccion->tokens, 1));

        agregar_a_paquete(paquete, &parametro, sizeof(int));
        enviar_paquete(paquete, socket_conexion_kernel_scheduler);
        destruir_paquete(paquete);
        break;
    }
    case INSTRUCCION_SLEEP:
    {
        log_info(logger, "#SYCALL POR SLEEP#");
        t_paquete *paquete = crear_paquete(OP_CPU_KS_SLEEP_REQUEST, crear_buffer());
        int parametro = atoi((char *)list_get(instruccion->tokens, 1));

        agregar_a_paquete(paquete, &parametro, sizeof(int));
        enviar_paquete(paquete, socket_conexion_kernel_scheduler);
        destruir_paquete(paquete);
        break;
    }
    case INSTRUCCION_STDOUT:
    {
        log_info(logger, "#SYCALL POR STDUOT#");
        t_paquete *paquete = crear_paquete(OP_CPU_KS_STDOUT_REQUEST, crear_buffer());
        char *regA = (char *)list_get(instruccion->tokens, 1);
        char *regB = (char *)list_get(instruccion->tokens, 2);
        uint32_t registroA;
        uint32_t registroB;

        if (!obtener_valor_registro(regA, &registroA) || !obtener_valor_registro(regB, &registroB)) {
            log_error(logger, "No se reconoció alguno de los registros");
            destruir_paquete(paquete);
            break;
        }

        registroA = mmu(registroA, registroB);

        if (registroA == -1) {
            destruir_paquete(paquete);
            break;
        }

        agregar_a_paquete(paquete, &registroA, sizeof(int));
        agregar_a_paquete(paquete, &registroB, sizeof(int));
        enviar_paquete(paquete, socket_conexion_kernel_scheduler);
        destruir_paquete(paquete);
        break;
    }
    
    case INSTRUCCION_STDIN:
    {
        log_info(logger, "#SYCALL POR STDIN#");
        t_paquete *paquete = crear_paquete(OP_CPU_KS_STDIN_REQUEST, crear_buffer());
        char *regA = (char *)list_get(instruccion->tokens, 1);
        char *regB = (char *)list_get(instruccion->tokens, 2);
        uint32_t registroA;
        uint32_t registroB;

        if (!obtener_valor_registro(regA, &registroA) || !obtener_valor_registro(regB, &registroB)) {
            log_error(logger, "No se reconoció alguno de los registros");
            destruir_paquete(paquete);
            break;
        }

        registroA = mmu(registroA, registroB);

        if (registroA == -1) {
            destruir_paquete(paquete);
            break;
        }

        agregar_a_paquete(paquete, &registroA, sizeof(int));
        agregar_a_paquete(paquete, &registroB, sizeof(int));
        enviar_paquete(paquete, socket_conexion_kernel_scheduler);
        destruir_paquete(paquete);
        break;
    }   
    case INSTRUCCION_INIT_PROC:
    {
        log_info(logger, "#SYCALL POR INIT PROC#");
        t_paquete *paquete = crear_paquete(OP_CPU_KS_INIT_PROC_REQUEST, crear_buffer());
        char *nombre_del_archivo_de_instrucciones = (char *)list_get(instruccion->tokens, 1);
        int prioridad = atoi((char *)list_get(instruccion->tokens, 2));

        log_info(logger, "PID: <%d> - Instruccion INIT_PROC - Archivo de instrucciones: <%s> - Prioridad: <%d>", g_pid_actual, nombre_del_archivo_de_instrucciones, prioridad);

        agregar_a_paquete(paquete, nombre_del_archivo_de_instrucciones, strlen(nombre_del_archivo_de_instrucciones) + 1);
        agregar_a_paquete(paquete, &prioridad, sizeof(int));
        enviar_paquete(paquete, socket_conexion_kernel_scheduler);
        destruir_paquete(paquete);
        break;
    }
    case INSTRUCCION_EXIT:
    {
        log_info(logger, "#SYCALL POR EXIT#");
        t_paquete *paquete = crear_paquete(OP_CPU_KS_EXIT_REQUEST, crear_buffer());
        enviar_paquete(paquete, socket_conexion_kernel_scheduler);
        destruir_paquete(paquete);
        break;
    }

    default:
        log_error(logger, "ERROR CON SYCALL");
        break;
    }
    // actualizacion de
    hubo_syscall = true;
}