#include "sycall_cpu.h"

//====================SYCALL=============================
//=======================================================

void fn_SYCALL(t_instruccion* instruccion){

    switch (instruccion->opcode)
    {

    case INSTRUCCION_MUTEX_CREATE:{
        log_info(logger, "#SYCALL POR MUTEX_CREATE#");
        t_paquete* paquete = crear_paquete(OP_CPU_KS_MUTEX_CREATE_REQUEST,crear_buffer());
        agregar_a_paquete(paquete,&(instruccion->opcode),sizeof(int));
        char* parametro = (char* )list_get(instruccion->tokens,1);
        int tamParametro = strlen(parametro)+1;
        agregar_a_paquete(paquete,parametro,tamParametro);
        agregar_a_paquete(paquete,&g_pid_actual,sizeof(uint32_t));
        enviar_paquete(paquete,socket_conexion_kernel_scheduler);
        destruir_paquete(paquete);
        break;}
    case INSTRUCCION_MUTEX_LOCK:{
        log_info(logger, "#SYCALL POR MUTEX LOCK#");
        t_paquete* paquete = crear_paquete(OP_CPU_KS_MUTEX_LOCK_REQUEST,crear_buffer());
        agregar_a_paquete(paquete,&(instruccion->opcode),sizeof(int));
        char* parametro = (char* )list_get(instruccion->tokens,1);
        int tamParametro = strlen(parametro)+1;
        agregar_a_paquete(paquete,parametro,tamParametro);
        agregar_a_paquete(paquete,&g_pid_actual,sizeof(uint32_t));
        enviar_paquete(paquete,socket_conexion_kernel_scheduler);
        destruir_paquete(paquete);
        break;}
    case INSTRUCCION_MUTEX_UNLOCK:{
        log_info(logger, "#SYCALL POR MUTEX_UNLOCK#");
        t_paquete* paquete = crear_paquete(OP_CPU_KS_MUTEX_UNLOCK_REQUEST,crear_buffer());
        agregar_a_paquete(paquete,&(instruccion->opcode),sizeof(int));
        char* parametro = (char* )list_get(instruccion->tokens,1);
        int tamParametro = strlen(parametro)+1;
        agregar_a_paquete(paquete,parametro,tamParametro);
        agregar_a_paquete(paquete,&g_pid_actual,sizeof(uint32_t));
        enviar_paquete(paquete,socket_conexion_kernel_scheduler);
        destruir_paquete(paquete);
        break;}
    case INSTRUCCION_MEM_ALLOC:{
        log_info(logger, "#SYCALL POR MEM ALLOC#");
        t_paquete* paquete = crear_paquete(OP_CPU_KS_MEM_ALLOC_REQUEST,crear_buffer());
        agregar_a_paquete(paquete,&(instruccion->opcode),sizeof(int));
        int parametroA = atoi((char*)list_get(instruccion->tokens,1));
        int parametroB = atoi((char*)list_get(instruccion->tokens,2));

        agregar_a_paquete(paquete,&parametroA,sizeof(int));
        agregar_a_paquete(paquete,&parametroB,sizeof(int));
        agregar_a_paquete(paquete,&g_pid_actual,sizeof(uint32_t));
        enviar_paquete(paquete,socket_conexion_kernel_scheduler);
        destruir_paquete(paquete);
        break;}
    case INSTRUCCION_MEM_FREE:{
        log_info(logger, "#SYCALL POR MEM_FREE#");
        t_paquete* paquete = crear_paquete(OP_CPU_KS_MEM_FREE_REQUEST,crear_buffer());
        agregar_a_paquete(paquete,&(instruccion->opcode),sizeof(int));
        int parametro = atoi((char*)list_get(instruccion->tokens,1));

        agregar_a_paquete(paquete,&parametro,sizeof(int));
        agregar_a_paquete(paquete,&g_pid_actual,sizeof(uint32_t));
        enviar_paquete(paquete,socket_conexion_kernel_scheduler);
        destruir_paquete(paquete);
        break;}
    case INSTRUCCION_SLEEP:{
        log_info(logger, "#SYCALL POR SLEEP#");
        t_paquete* paquete = crear_paquete(OP_CPU_KS_SLEEP_REQUEST,crear_buffer());
        agregar_a_paquete(paquete,&(instruccion->opcode),sizeof(int));
        int parametro = atoi((char*)list_get(instruccion->tokens,1));

        agregar_a_paquete(paquete,&parametro,sizeof(int));
        agregar_a_paquete(paquete,&g_pid_actual,sizeof(uint32_t));
        enviar_paquete(paquete,socket_conexion_kernel_scheduler);
        destruir_paquete(paquete);
        break;}
    case INSTRUCCION_STDOUT:{
        log_info(logger, "#SYCALL POR STDUOT#");
        t_paquete* paquete = crear_paquete(OP_CPU_KS_STDOUT_REQUEST,crear_buffer());
        agregar_a_paquete(paquete,&(instruccion->opcode),sizeof(int));
        char* regA = (char* )list_get(instruccion->tokens,1);
        char* regB = (char* )list_get(instruccion->tokens,2);
        sycall_registro registroA = convertir_registro_a_enum(regA);
        sycall_registro registroB = convertir_registro_a_enum(regB);

        agregar_a_paquete(paquete,&registroA,sizeof(sycall_registro));
        agregar_a_paquete(paquete,&registroB,sizeof(sycall_registro));
        agregar_a_paquete(paquete,&g_pid_actual,sizeof(uint32_t));
        enviar_paquete(paquete,socket_conexion_kernel_scheduler);
        destruir_paquete(paquete);
        break;}
    case INSTRUCCION_STDIN:{
        log_info(logger, "#SYCALL POR STDIN#");
        t_paquete* paquete = crear_paquete(OP_CPU_KS_STDIN_REQUEST,crear_buffer());
        agregar_a_paquete(paquete,&(instruccion->opcode),sizeof(int));
        char* regA = (char* )list_get(instruccion->tokens,1);
        char* regB = (char* )list_get(instruccion->tokens,2);
        sycall_registro registroA = convertir_registro_a_enum(regA);
        sycall_registro registroB = convertir_registro_a_enum(regB);

        agregar_a_paquete(paquete,&registroA,sizeof(sycall_registro));
        agregar_a_paquete(paquete,&registroB,sizeof(sycall_registro));
        agregar_a_paquete(paquete,&g_pid_actual,sizeof(uint32_t));
        enviar_paquete(paquete,socket_conexion_kernel_scheduler);
        destruir_paquete(paquete);
        break;}
    case INSTRUCCION_INIT_PROC:{
        log_info(logger, "#SYCALL POR INIT PROC#");
        t_paquete* paquete = crear_paquete(OP_CPU_KS_INIT_PROC_REQUEST,crear_buffer());
        //agregar_a_paquete(paquete,&(instruccion->opcode),sizeof(int));
        char* nombre_del_archivo_de_instrucciones = (char*)list_get(instruccion->tokens,1);
        int prioridad = atoi((char*)list_get(instruccion->tokens,2));

        log_info(logger,"PID: <%d> - Instruccion INIT_PROC - Archivo de instrucciones: <%s> - Prioridad: <%d>",g_pid_actual,nombre_del_archivo_de_instrucciones,prioridad);
        
        agregar_a_paquete(paquete,nombre_del_archivo_de_instrucciones,strlen(nombre_del_archivo_de_instrucciones)+1);
        agregar_a_paquete(paquete,&prioridad,sizeof(int));
        agregar_a_paquete(paquete,&g_pid_actual,sizeof(uint32_t));
        enviar_paquete(paquete,socket_conexion_kernel_scheduler);
        destruir_paquete(paquete);
        break;
    }
    case INSTRUCCION_EXIT:{
        log_info(logger, "#SYCALL POR EXIT#");
        t_paquete* paquete = crear_paquete(OP_CPU_KS_EXIT_REQUEST,crear_buffer());
        agregar_a_paquete(paquete,&(instruccion->opcode),sizeof(int));
        agregar_a_paquete(paquete,&g_pid_actual,sizeof(uint32_t));
        enviar_paquete(paquete,socket_conexion_kernel_scheduler);
        destruir_paquete(paquete);
        break;
    }

    
    default:
        log_error(logger,"ERROR CON SYCALL");
        break;
    }
    //actualizacion de 
    hubo_syscall = true;
}