#include "instrucciones_cpu.h"

extern t_list* lista_de_sticks;

//==========================================================
//===============FUNCIONES DE EJECUCION=====================
//==========================================================
void fn_instruccion_NOOP(t_instruccion* instruccion) {
    // No hace nada
}

void fn_instruccion_SET(t_instruccion* instruccion) {

    char* registroInvolucrado = (char* )list_get(instruccion->tokens,1);
    uint8_t* registro = registro_16bits_involucrado(registroInvolucrado); //RETORNA UN PUNTERO PARA MODIFICAR EL VALOR DEL MISMO YA SEA AX,BX... etc
    int valor = atoi((char*)list_get(instruccion->tokens, 2));
    *registro = valor; //ACTUALIZAMOS EL VALOR DEL REGISTRO EN CUESTION
    registro = NULL;
    
}
void fn_instruccion_SUM(t_instruccion* instruccion){
    char* registroInvolucradoA = (char* )list_get(instruccion->tokens,1);
    char* registroInvolucradoB = (char* )list_get(instruccion->tokens,2);
    uint8_t* registroA = registro_16bits_involucrado(registroInvolucradoA);
    uint8_t* registroB = registro_16bits_involucrado(registroInvolucradoB);

    *registroB = *registroB + *registroA;
    registroA = NULL;
    registroB = NULL;
}

void fn_instruccion_SUB(t_instruccion* instruccion){
    char* registroInvolucradoA = (char* )list_get(instruccion->tokens,1);
    char* registroInvolucradoB = (char* )list_get(instruccion->tokens,2);
    uint8_t* registroA = registro_16bits_involucrado(registroInvolucradoA);
    uint8_t* registroB = registro_16bits_involucrado(registroInvolucradoB);

    *registroB = *registroA - *registroB;
    registroA = NULL;
    registroB = NULL;
}



void fn_instruccion_JNZ(t_instruccion* instruccion){
    char* registroInvolucrado = (char* )list_get(instruccion->tokens,1);
    int valor = atoi((char*)list_get(instruccion->tokens,2));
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
    int direccion_fisica_SI;
    int direccion_fisica_DI;
    void* parametro;

    char* registroInvolucrado = (char* )list_get(instruccion->tokens,1);
    if(tipoDeRegistro(registroInvolucrado) == 1){
        parametro = registro_16bits_involucrado(registroInvolucrado);
    }else if(tipoDeRegistro(registroInvolucrado) == 2){
        parametro = registro_32bits_involucrado(registroInvolucrado);
    }

    uint32_t* registroSI = registro_32bits_involucrado("SI");
    uint32_t* registroDI = registro_32bits_involucrado("DI");

    direccion_fisica_SI = mmu(*registroSI,*(int*)parametro);
    direccion_fisica_DI = mmu(*registroDI,*(int*)parametro);
    

    // orden de lo que se envia [COD_OP|DIRECCIOn A COPIAR|DIRECCION A PEGAR|TAMAÑO A COPIAR]
    t_paquete* paquete = crear_paquete(OP_CPU_KM_READ_MEMORY_REQUEST,crear_buffer());
    agregar_a_paquete(paquete,&direccion_fisica_SI,sizeof(uint32_t));
    agregar_a_paquete(paquete,&direccion_fisica_DI,sizeof(uint32_t));
    agregar_a_paquete(paquete,parametro,sizeof(int));

    destruir_paquete(paquete);
    
}

void fn_instruccion_MOVE_IN(t_instruccion* instruccion){
    int direccion_fisica;
    void* parametro;
    int tam;
    char* registroInvolucrado = (char* )list_get(instruccion->tokens,1);
    info_server* stick_inicial_a_usar;
    
    


    if(tipoDeRegistro(registroInvolucrado) == 1){
        parametro = registro_16bits_involucrado(registroInvolucrado);
        tam = 1;
    }else if(tipoDeRegistro(registroInvolucrado) == 2){
        parametro = registro_32bits_involucrado(registroInvolucrado);
        tam = 4;
    }
    else{
        log_warning(logger,"--REGISTRO NO ENCONTRADO--");
    }

    uint32_t* registroSI = registro_32bits_involucrado("SI");
    direccion_fisica = mmu(*registroSI,tam);
    stick_inicial_a_usar = lista_de_stick_filter(lista_de_sticks,direccion_fisica);

    //logica para leer uno o mas sticks
    leer_uno_o_mas_sticks(lista_de_sticks,stick_inicial_a_usar,direccion_fisica,tam,parametro);
    

    log_info(logger, "PID: <%d> - Acción: <LEER> - Dirección Física: <%d> - Valor: <%u>",g_pid_actual,direccion_fisica, *(int*)parametro);
    parametro = NULL;
    registroSI = NULL;

}

void fn_instruccion_MOVE_OUT(t_instruccion* instruccion){
    int direccion_fisica;
    int verificacion = 0;
    void* parametro;
    int tam;
    info_server* stick_para_usar;
    int offset_desde_la_base_del_stick;



    char* registroInvolucrado = (char* )list_get(instruccion->tokens,1);
    if(tipoDeRegistro(registroInvolucrado) == 1){
        parametro = registro_16bits_involucrado(registroInvolucrado);
        tam = 1;
    }else if(tipoDeRegistro(registroInvolucrado) == 2){
        parametro = registro_32bits_involucrado(registroInvolucrado);
        tam = 4;
    }

    uint32_t* registroDI = registro_32bits_involucrado("DI");
    direccion_fisica = mmu(*registroDI, tam);

    //logica para escribir uno o mas sticks
    stick_para_usar = lista_de_stick_filter(lista_de_sticks,&direccion_fisica);
    offset_desde_la_base_del_stick = direccion_fisica - stick_para_usar->base;
    verificacion = escribir_uno_o_mas_sticks(lista_de_sticks,stick_para_usar,direccion_fisica,tam,parametro);


    if(verificacion == 1){
        log_info(logger, "EL PROCESO DE ESCRITURA SE REALIZO CORRECTAMENTE (INSTRUCCION: MOVE_OUT)");
    }
    else {
        log_error(logger, "EL PROCESO DE ESCRITURA NO SE REALIZO CORRECTAMENTE (INSTRUCCION: MOVE_OUT");
    }

    log_info(logger, "PID: <%d> - Acción: <ESCRIBIR> - Dirección  Física: <%d> - Valor: <%u>",g_pid_actual,direccion_fisica,*(int*)parametro);


    parametro = NULL;
    registroDI = NULL;

}