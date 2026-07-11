#include "instrucciones_cpu.h"

extern t_list* lista_de_sticks;

//==========================================================
//===============FUNCIONES DE EJECUCION=====================
//==========================================================
void fn_instruccion_NOOP(t_instruccion* instruccion) {
    // No hace nada
}

void fn_instruccion_SET(t_instruccion* instruccion) {

    char* registroInvolucrado = list_get(instruccion->tokens,1);
    uint8_t* registro = registro_16bits_involucrado(registroInvolucrado); //RETORNA UN PUNTERO PARA MODIFICAR EL VALOR DEL MISMO YA SEA AX,BX... etc
    int valor = atoi((char*)list_get(instruccion->tokens, 2));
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

    char* registroInvolucrado = list_get(instruccion->tokens,1);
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
    char* registroInvolucrado = list_get(instruccion->tokens,1);
    info_server* stick_para_usar;
    int offset_desde_el_stick;
    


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
    int tam_completo = tam;
    stick_para_usar = lista_de_stick_filter(lista_de_sticks,direccion_fisica);
    offset_desde_el_stick = direccion_fisica - stick_para_usar->base;

    if(stick_para_usar->tamanio - offset_desde_el_stick < tam){ //aqui lo que queremos copiar supera el tamaño del stick y precisamos leer contenido en mas de 1 stick
        //logica para leer mas de 1 stick
        void* aux;
        info_server* stick_actual;
        int siguente_stick_index = 1; //contador para recorrer la lista de sitick
        void* dato = malloc(4);
        aux = leer_datos_de_memoria(stick_para_usar->socket,offset_desde_el_stick,tam);
        memcpy(dato,aux,tam);
        tam = tam - (stick_para_usar->tamanio - offset_desde_el_stick); // actualizamos el tamanio a leer despues de hacer la lectura al stick anterior
        int offset_aux = (stick_para_usar->tamanio - offset_desde_el_stick);

        while(1){
            stick_actual = list_get(lista_de_sticks,stick_para_usar->index + siguente_stick_index); // el stick siguente al anterior
            if(tam < stick_actual->tamanio){ // en caso de que haya que copiar solo una seccion del stick y finalmente ahi termina la lectura
                aux = leer_datos_de_memoria(stick_actual,0,tam); //leera los ultimos bytes restantes parado en la base del ultimo stick
                memcpy((char*)dato + offset_aux ,aux,tam);
                memcpy(parametro,dato,tam_completo);

            }
            aux = leer_datos_de_memoria(stick_actual->socket,0,stick_actual->tamanio); // leera un stick completo 
            memcpy((char*)dato + offset_aux ,aux,stick_actual->tamanio); // se posiciona al final
            offset_aux = offset_aux + stick_actual->tamanio;

            tam = tam - (stick_actual->tamanio);
            siguente_stick_index++;


        }
    }
    void* dato = leer_datos_de_memoria(stick_para_usar->socket,offset_desde_el_stick,tam);
    memcpy(parametro, dato, tam_completo);

    log_info(logger, "PID: <%d> - Acción: <LEER> - Dirección Física: <%d> - Valor: <%u>",g_pid_actual,direccion_fisica, *(int*)parametro);
    parametro = NULL;
    registroSI = NULL;

}

void fn_instruccion_MOVE_OUT(t_instruccion* instruccion){
    int direccion_fisica;
    void* parametro;
    int tam;
    char* registroInvolucrado = list_get(instruccion->tokens,1);
    if(tipoDeRegistro(registroInvolucrado) == 1){
        parametro = registro_16bits_involucrado(registroInvolucrado);
        tam = 1;
    }else if(tipoDeRegistro(registroInvolucrado) == 2){
        parametro = registro_32bits_involucrado(registroInvolucrado);
        tam = 4;
    }

    uint32_t* registroDI = registro_32bits_involucrado("DI");

    direccion_fisica = mmu(*registroDI, tam);

    // enviar datos de escritura a km [COD_OP|DIR.FISICA|CONTENIDO A ESCRIBIR]
    log_info(logger, "PID: <%d> - Acción: <ESCRIBIR> - Dirección  Física: <%d> - Valor: <%u>",g_pid_actual,direccion_fisica,*(int*)parametro);

    t_paquete* paquete = crear_paquete(OP_CPU_KM_WRITE_MEMORY_REQUEST,crear_buffer());
    agregar_a_paquete(paquete,&direccion_fisica,sizeof(int));
    agregar_a_paquete(paquete,parametro,tam);
    destruir_paquete(paquete);

    parametro = NULL;
    registroDI = NULL;

}