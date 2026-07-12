#include "funciones_cpu.h"


void actualizar_contexto_ejecucion(t_exec_context* contexto_recibido) {
    // Aquí iría la lógica para actualizar el contexto de ejecución global del CPU con los registros recibidos en la lista de valores.
    // Se asume que los valores están en un orden específico, por ejemplo: [PC, AX, BX, CX, DX, EAX, EBX, ECX, EDX, SI, DI]
    g_contexto_ejecucion->PC = contexto_recibido->PC;
    g_contexto_ejecucion->AX = contexto_recibido->AX;
    g_contexto_ejecucion->BX = contexto_recibido->BX;
    g_contexto_ejecucion->CX = contexto_recibido->CX;
    g_contexto_ejecucion->DX = contexto_recibido->DX;
    g_contexto_ejecucion->EAX = contexto_recibido->EAX;
    g_contexto_ejecucion->EBX = contexto_recibido->EBX;
    g_contexto_ejecucion->ECX = contexto_recibido->ECX;
    g_contexto_ejecucion->EDX = contexto_recibido->EDX;
    g_contexto_ejecucion->SI = contexto_recibido->SI;
    g_contexto_ejecucion->DI = contexto_recibido->DI;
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
    return resultado;
    
}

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

int tipoDeRegistro(char* registro){

    if(strcmp(registro, "AX") == 0 ||
       strcmp(registro, "BX") == 0 ||
       strcmp(registro, "CX") == 0 ||
       strcmp(registro, "DX") == 0){
        return 1;
    }

    if(strcmp(registro, "EAX") == 0 ||
       strcmp(registro, "EBX") == 0 ||
       strcmp(registro, "ECX") == 0 ||
       strcmp(registro, "EDX") == 0){
        return 2;
    }

    return -1;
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



int mmu(int direccion_logica, int tam_a_leer_o_escribir){
    int segmento;
    int desplazamiento;
    int direccion_fisica;

    int tam_max_segment = config_get_int_value(config,"SEGMENT_MAX_SIZE");

    segmento = floor(direccion_logica/tam_max_segment);
    desplazamiento = direccion_logica % tam_max_segment;

    t_paquete* paquete = crear_paquete(OP_CPU_KM_SEGMENT_REQUEST,crear_buffer());
    agregar_a_paquete(paquete,&segmento,sizeof(int));
    enviar_paquete(paquete,socket_conexion_kernel_memory);
    // esperamos a que nos llegue la base y segmento a variables globales "base" y "limite"
    sem_wait(&sem2);
    // ya fueron inicializados
    // base;
    // limite;

    // verificacion de #SEGMENT FAULT
    if(desplazamiento + tam_a_leer_o_escribir < *limite){
        direccion_fisica = *base + desplazamiento;
        return direccion_fisica;
    }else {
        log_error(logger,"#SEGMENT FAULT");
        t_paquete* paquete = crear_paquete(OP_SEGMENT_FAULT, crear_buffer());
        agregar_a_paquete(paquete, &g_pid_actual, sizeof(uint32_t));
        enviar_paquete(paquete,socket_conexion_kernel_scheduler);
        destruir_paquete(paquete);

        enviar_contexto_a_kernel_memory(); 



        return -1;
    } 

}

info_server* lista_de_stick_filter(t_list* lista_de_sticks ,int direccion_fisica){
    int i = 0;
    info_server* stick_actual = (info_server* )list_get(lista_de_sticks,0);

    while(direccion_fisica > stick_actual->base){
        i++;
        stick_actual = (info_server* )list_get(lista_de_sticks,i);
        
    
    }
    
    return (info_server* )list_get(lista_de_sticks,i);
}

void hilo_por_cada_stick(t_list* lista){
    int indice_real;

    int index = list_size(lista); // se empieza desde el ultimo

    while(1<=index){
        info_server* stick_actual = (info_server* )list_get(lista,index-1);
        if(stick_actual->activo == true){
            index = 0;
        }
        indice_real = index - 1;
        pthread_create(&stick_actual->hilo_stick, NULL,conectar_servidor_stick(&(indice_real)), NULL);
        index--;
    }

}
void* peticion_de_datos_a_memoria(info_server* stick_actual ,int offset,int tamanio_de_contenido,void* contenido, op_code COD_OP_LECTURA_O_ESCRITURA){ //
    

    if(stick_actual->activo == false){
        log_error(logger, "===#NO ESTA HABILITADA LA CONEXION CON EL STICK(%d)====",stick_actual->index);
        return NULL;
    }
    if(stick_actual->tamanio< offset + tamanio_de_contenido){
        log_error (logger,"===LA CANTIDAD DE BYTES DE LERR/ESCRIBIR SUPERA AL TAMANIO DEL STICK===");
    }
    int socket_conexion_stick_actual = stick_actual->socket;
    //enviamos offset y flujo de bytes a leer
    t_paquete* paquete = crear_paquete(COD_OP_LECTURA_O_ESCRITURA,crear_buffer());
    agregar_a_paquete(paquete,&offset,sizeof(int));
    agregar_a_paquete(paquete,&tamanio_de_contenido,sizeof(int));

    
    if(COD_OP_LECTURA_O_ESCRITURA == OP_CPU_MS_WRITE){
        agregar_a_paquete(paquete, contenido,tamanio_de_contenido);
        log_info(logger,"=#ENVIANDO PAQUETE CON INFORMACION DE ESCRITURA A MEMORY STICK#=");
    }
    else if(COD_OP_LECTURA_O_ESCRITURA == OP_CPU_MS_READ){
        log_info(logger, "=#ENVIANDO PAQUETE CON INFORMACION DE LECTURA A MEMORY STICK");
    }
    else{
        log_error(logger,"=#NO SE RECONOCIO EL CODIGO DE OPERACION PARA SOLICITARLE UNA OPERACION A MEMORY STICK");

        destruir_paquete(paquete);
    }

    enviar_paquete(paquete, socket_conexion_stick_actual);
    
    destruir_paquete(paquete);


        int cod_op = recibir_cod_op(socket_conexion_stick_actual);
        if (cod_op <= 0) {
            log_error(logger, "Error al recibir la operación del Stick.");
            close(socket_conexion_stick_actual);
        return NULL;
        }


        switch (cod_op)
        {
        case OP_MS_CPU_READ_RESP:{ //flujo de bytes que se leyeron
            t_list* respuesta = recibir_paquete(socket_conexion_stick_actual);
            void* dato = list_get(respuesta,0);
            return dato;
            break;
        }
        case OP_MS_CPU_WRITE_RESP:{
            t_list* valor = recibir_paquete(socket_conexion_stick_actual);
            int* confirmacion = confirmacion = (int* )list_get(valor,0);
            return confirmacion;

            break;
        }

         
        default:{
            log_error(logger,"ERROR CON EL CODIGO DE OPERACION RECIBIR DATOS DE LECTURA/ESCRITURA DEL MEMORY STICK");
            return NULL;

            break;
        }
        }

    

}
void* leer_uno_o_mas_sticks(t_list* lista_de_sticks, info_server* stick_actual,int direccion_fisica, int tam_a_leer, void* destino_final){
    int tam_completo = tam_a_leer;
    int offset_desde_el_stick = direccion_fisica - stick_actual->base;
    op_code OPERACION = OP_CPU_MS_READ;

    //si lo que vamos a leer ocupara mas de 1 stick
    if(stick_actual->tamanio - offset_desde_el_stick < tam_a_leer ){//aqui lo que queremos copiar supera el tamaño del stick y precisamos leer contenido en mas de 1 stick
        //logica para leer mas de 1 stick
        void* aux;
        info_server* stick_actual_aux;
        int siguente_stick_index = 1; //contador para recorrer la lista de sitick
        void* dato = malloc(tam_a_leer);
        int tam_fraccion_restante_del_primer_stick = stick_actual->tamanio - offset_desde_el_stick; //el cachito restamte del stick inical que hay que leer
        aux = peticion_de_datos_a_memoria(stick_actual,offset_desde_el_stick,tam_fraccion_restante_del_primer_stick,NULL,OPERACION);
        memcpy(dato,aux,tam_fraccion_restante_del_primer_stick);
        //a este punto ya se leyo la fraccion fianl del primer stick
        tam_a_leer = tam_a_leer - tam_fraccion_restante_del_primer_stick; // actualizamos el tamanio a leer despues de hacer la lectura al stick anterior
        int offset_aux = tam_fraccion_restante_del_primer_stick;

        while(1){
            stick_actual_aux = (info_server* )list_get(lista_de_sticks,stick_actual->index + siguente_stick_index); // el stick siguente al anterior
            if(tam_a_leer < stick_actual_aux->tamanio){ // en caso de que haya que copiar solo una seccion del stick y finalmente ahi termina la lectura
                aux = peticion_de_datos_a_memoria(stick_actual_aux,0,tam_a_leer,NULL, OPERACION); //leera los ultimos bytes restantes parado en la base del ultimo stick
                memcpy((char*)dato + offset_aux ,aux,tam_a_leer);
                memcpy(destino_final,dato,tam_completo);
                free(dato);
                return NULL;
                

            }
            aux = peticion_de_datos_a_memoria(stick_actual_aux,0,stick_actual_aux->tamanio,NULL, OPERACION); // leera un stick completo 
            memcpy((char*)dato + offset_aux ,aux,stick_actual_aux->tamanio); // se posiciona al final
            offset_aux = offset_aux + stick_actual_aux->tamanio;

            tam_a_leer = tam_a_leer - offset_aux; // se ira rebajando hasta que el tamaño sea menor al tamaño de un stick
            siguente_stick_index++;


        }
        
    }
    
    void* dato = peticion_de_datos_a_memoria(stick_actual,offset_desde_el_stick,tam_completo,NULL,OPERACION);
    memcpy(destino_final, dato, tam_completo);
    return NULL;
    
}
void confirmar_escritura_correcta(info_server* stick_actual, int confirmacion){
    if(confirmacion == 1){
        log_info(logger, "==SE ESCRIBIO CORRECTAMENTE EN EL STICK: %d ==", stick_actual->index);
    }
    else{
        log_error(logger, "==OCURRIO UN ERROR EN LA ESCRITURA DEL STICK: %d ==", stick_actual->index);
    }
}

int escribir_uno_o_mas_sticks(t_list* lista_de_sticks, info_server* stick_actual,int direccion_fisica, int tam_a_escribir,void* contenido){
    int verificacion = 0;
    int tam_completo = tam_a_escribir; 
    int offset_desde_el_stick = direccion_fisica - stick_actual->base;
    op_code ESCRIBIR = OP_CPU_MS_WRITE;

    //si lo que vamos a escribir ocupa mas de 1 stick
    if(stick_actual->tamanio - offset_desde_el_stick < tam_a_escribir){
        int tam_fraccion_restante_del_primer_stick = stick_actual->tamanio - offset_desde_el_stick;
        int offset_aux = tam_fraccion_restante_del_primer_stick;
        void* aux = malloc(tam_a_escribir); //tamaño maximo
        int siguente_stick_index = 1;
        info_server* stick_actual_aux;
        memcpy(aux,contenido,tam_fraccion_restante_del_primer_stick);
        
        int confirmacion = *(int* )peticion_de_datos_a_memoria(stick_actual,offset_desde_el_stick,tam_fraccion_restante_del_primer_stick,aux,ESCRIBIR);
        confirmar_escritura_correcta(stick_actual,confirmacion); //logs de confirmacion O error
        tam_a_escribir = tam_a_escribir - tam_fraccion_restante_del_primer_stick; // actualizando el tamaño de lectura
        while(1){
            //aca si no esntra al if, es porque tiene que leer un stick completo
            stick_actual_aux = (info_server* )list_get(lista_de_sticks, siguente_stick_index);
            if(tam_a_escribir<stick_actual_aux->tamanio){
                memcpy(aux,(char* )contenido + offset_aux, tam_a_escribir);
                confirmacion = *(int* )peticion_de_datos_a_memoria(stick_actual_aux,0,tam_a_escribir,aux,ESCRIBIR);
                confirmar_escritura_correcta(stick_actual_aux,confirmacion);
                free(aux);
                return confirmacion;

            }
            memcpy(aux,(char*)contenido + offset_aux,stick_actual_aux->tamanio);
            confirmacion = *(int* )peticion_de_datos_a_memoria(stick_actual_aux,0,stick_actual_aux->tamanio,aux,ESCRIBIR);//escribir el stick completo
            confirmar_escritura_correcta(stick_actual_aux,confirmacion);
            offset_aux = offset_aux + stick_actual_aux->tamanio;
            tam_a_escribir = tam_a_escribir - offset_aux; //actualizando el tamaño a escribir, se va reduciendo
            siguente_stick_index++;
        }

    }

    verificacion = *(int* )peticion_de_datos_a_memoria(stick_actual,offset_desde_el_stick,tam_completo,contenido, ESCRIBIR);
    confirmar_escritura_correcta(stick_actual,verificacion);
    return verificacion; // retorna 1 o 0
}