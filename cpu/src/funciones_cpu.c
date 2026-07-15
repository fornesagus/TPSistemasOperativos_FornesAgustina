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

void incrementarPC(){
    g_contexto_ejecucion->PC++;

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

    // verificacion de #SEGMENT FAULT
    if(desplazamiento + tam_a_leer_o_escribir < *limite){
        direccion_fisica = *base + desplazamiento;
        return direccion_fisica;
    }else {
        log_error(logger,"#SEGMENT FAULT");
        t_paquete* paquete = crear_paquete(1, crear_buffer());//OP_SEGMENT_FAULT, TO DO: que hace? que indica? revisar si no existe otro enum que haga lo mismo.
        agregar_a_paquete(paquete, &g_pid_actual, sizeof(uint32_t));
        enviar_paquete(paquete,socket_conexion_kernel_scheduler);
        destruir_paquete(paquete);

        enviar_contexto_a_kernel_memory(); 

        return -1;
    } 
}

t_memory_stick* get_memory_stick_por_direccion(int dir_fisica) {

    for(int i = 0; i < list_size(lista_sticks); i++) {

        t_memory_stick* stick = list_get(lista_sticks, i);

        int inicio = stick->base_fisica;
        int fin = stick->base_fisica + stick->size;

        if(dir_fisica >= inicio && dir_fisica < fin) {
            return stick;
        }
    }

    return NULL;
}

int read_memory(int dir_fisica, int size_read, void* buffer_resultado){

    int bytes_restantes = size_read;
    int offset_buffer = 0;
    int dir_fisica_actual = dir_fisica;

    while (bytes_restantes > 0) {
        t_memory_stick* stick = get_memory_stick_por_direccion(dir_fisica_actual);

        if (stick == NULL) {
            log_error(
                logger,
                "No se encontró Memory Stick para dirección física %d",
                dir_fisica_actual
            );

            return -1;
        }

        int offset_stick = dir_fisica_actual - stick->base_fisica;
        int espacio_disponible = stick->size - offset_stick;

        int bytes_a_leer =
            bytes_restantes < espacio_disponible
                ? bytes_restantes
                : espacio_disponible;

        int resultado = read_in_memory_stick(
            stick,
            dir_fisica_actual,
            bytes_a_leer,
            buffer_resultado + offset_buffer
        );

        if (resultado !=0) {
            return -1;
        }

        dir_fisica_actual += bytes_a_leer;
        offset_buffer += bytes_a_leer;
        bytes_restantes -= bytes_a_leer;
    }
    return 0;
}

int write_memory(int dir_fisica,int size, void* buffer_datos) {
    if (size <= 0) {
        return -1;
    }

    int bytes_restantes = size;
    int offset_buffer = 0;
    int dir_fisica_actual = dir_fisica;

    while (bytes_restantes > 0) {
        t_memory_stick* stick = get_memory_stick_por_direccion(dir_fisica_actual);

        if (stick == NULL) {
            log_error(
                logger,
                "No se encontró Memory Stick para dirección física %d",
                dir_fisica_actual
            );

            return -1;
        }

        int offset_stick = dir_fisica_actual - stick->base_fisica;
        int espacio_disponible = stick->size - offset_stick;

        int bytes_a_escribir =
            bytes_restantes < espacio_disponible
                ? bytes_restantes
                : espacio_disponible;

        int resultado = write_in_memory_stick(
            stick,
            dir_fisica_actual,
            bytes_a_escribir,
            buffer_datos + offset_buffer
        );

        if (resultado != 0) {
            return -1;
        }

        dir_fisica_actual += bytes_a_escribir;
        offset_buffer += bytes_a_escribir;
        bytes_restantes -= bytes_a_escribir;
    }

    return 0;
}

int read_in_memory_stick(t_memory_stick* stick, int dir_fisica, int size, void* buffer_resultado)
{
    t_paquete* paquete = crear_paquete(OP_MS_READ_REQUEST, crear_buffer());

    agregar_a_paquete(paquete, &dir_fisica, sizeof(int));
    agregar_a_paquete(paquete, &size, sizeof(int));

    enviar_paquete(paquete, stick->socket_conexion);
    destruir_paquete(paquete);

    int cod_respuesta = recibir_cod_op(stick->socket_conexion);

    if (cod_respuesta != OP_MS_READ_RESP) {
        return -1;
    }

    t_list* datos = recibir_paquete(stick->socket_conexion);

    void* datos_leidos = list_get(datos, 0);
    memcpy(buffer_resultado, datos_leidos, size);
    list_destroy_and_destroy_elements(datos, free);

    return 0;
}


int write_in_memory_stick(t_memory_stick* stick, int dir_fisica, int size, void* buffer_datos)
{
    t_paquete* paquete = crear_paquete(OP_MS_WRITE_REQUEST, crear_buffer());

    agregar_a_paquete(paquete, &dir_fisica, sizeof(int));
    agregar_a_paquete(paquete, &size, sizeof(int));
    agregar_a_paquete(paquete, buffer_datos, size);
    enviar_paquete(paquete, stick->socket_conexion);
    destruir_paquete(paquete);

    int cod_respuesta = recibir_cod_op(stick->socket_conexion);
    if (cod_respuesta == OP_MS_WRITE_DONE) {
        return 0;
    }

    return -1;
}


bool obtener_valor_registro(char* nombre_registro, uint32_t* valor) {
    int tipo_registro = tipoDeRegistro(nombre_registro);

    if (tipo_registro == 1) {
        uint8_t* registro = registro_16bits_involucrado(nombre_registro);

        if (registro == NULL) {
            return false;
        }

        *valor = (uint32_t)(*registro);
        return true;
    }

    if (tipo_registro == 2) {
        uint32_t* registro = registro_32bits_involucrado(nombre_registro);

        if (registro == NULL) {
            return false;
        }

        *valor = *registro;
        return true;
    }

    log_error(logger, "No se reconoció el registro %s", nombre_registro);
    return false;
}