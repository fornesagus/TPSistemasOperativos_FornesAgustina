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
    int resultado = -1; //Si llega una instrucción basura no debe devolver basura a mem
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

uint8_t* obtener_registro_8_bits(const char* nombre_registro) {
    if (nombre_registro == NULL) return NULL;

    if (strcmp(nombre_registro, "AX") == 0) return &g_contexto_ejecucion->AX;
    if (strcmp(nombre_registro, "BX") == 0) return &g_contexto_ejecucion->BX;
    if (strcmp(nombre_registro, "CX") == 0) return &g_contexto_ejecucion->CX;
    if (strcmp(nombre_registro, "DX") == 0) return &g_contexto_ejecucion->DX;

    return NULL;
}

uint32_t* obtener_registro_32_bits(const char* nombre_registro) {
    if (nombre_registro == NULL) return NULL;

    if (strcmp(nombre_registro, "PC") == 0) return &g_contexto_ejecucion->PC;
    if (strcmp(nombre_registro, "EAX") == 0) return &g_contexto_ejecucion->EAX;
    if (strcmp(nombre_registro, "EBX") == 0) return &g_contexto_ejecucion->EBX;
    if (strcmp(nombre_registro, "ECX") == 0) return &g_contexto_ejecucion->ECX;
    if (strcmp(nombre_registro, "EDX") == 0) return &g_contexto_ejecucion->EDX;
    if (strcmp(nombre_registro, "SI") == 0) return &g_contexto_ejecucion->SI;
    if (strcmp(nombre_registro, "DI") == 0) return &g_contexto_ejecucion->DI;

    return NULL;
}

t_tamanio_registro obtener_tamanio_registro(const char* nombre_registro) {
    if (obtener_registro_8_bits(nombre_registro) != NULL) return REGISTRO_8_BITS;
    if (obtener_registro_32_bits(nombre_registro) != NULL) return REGISTRO_32_BITS;

    return REGISTRO_INVALIDO;
}

bool leer_registro(const char* nombre_registro, uint32_t* valor) {
    if (nombre_registro == NULL || valor == NULL) return false;

    t_tamanio_registro tamanio = obtener_tamanio_registro(nombre_registro);

    if (tamanio == REGISTRO_8_BITS) {
        uint8_t* registro = obtener_registro_8_bits(nombre_registro);
        *valor = (uint32_t)*registro;
        return true;
    }

    if (tamanio == REGISTRO_32_BITS) {
        uint32_t* registro = obtener_registro_32_bits(nombre_registro);
        *valor = *registro;
        return true;
    }

    log_error(logger, "Registro no reconocido: %s", nombre_registro);
    return false;
}

bool escribir_registro(const char* nombre_registro, uint32_t valor) {
    if (nombre_registro == NULL) return false;

    t_tamanio_registro tamanio = obtener_tamanio_registro(nombre_registro);

    if (tamanio == REGISTRO_8_BITS) {
        uint8_t* registro = obtener_registro_8_bits(nombre_registro);
        *registro = (uint8_t)valor;
        return true;
    }

    if (tamanio == REGISTRO_32_BITS) {
        uint32_t* registro = obtener_registro_32_bits(nombre_registro);
        *registro = valor;
        return true;
    }

    log_error(logger, "Registro no reconocido: %s", nombre_registro);
    return false;
}

void incrementarPC(){
    g_contexto_ejecucion->PC++;

}

int mmu(int direccion_logica, int tam_a_leer_o_escribir) {
    int segmento = direccion_logica / tam_max_segment;
    int desplazamiento = direccion_logica % tam_max_segment;

    t_paquete* paquete = crear_paquete(OP_CPU_KM_SEGMENT_REQUEST, crear_buffer());
    agregar_a_paquete(paquete, &segmento, sizeof(int));
    enviar_paquete(paquete, socket_conexion_kernel_memory);
    destruir_paquete(paquete);

    int cod_op = recibir_cod_op(socket_conexion_kernel_memory);

    if (cod_op != OP_CPU_KM_SEGMENT_REQUEST_RESP) {
        log_error(logger, "Respuesta inesperada al solicitar el segmento %d. Opcode recibido: %d", segmento, cod_op);
        return -1;
    }
    // MMU envía la solicitud y recibe directamente la respuesta
    // Ya no espera un semáforo que nunca podía desbloquearse.
    t_list* respuesta = recibir_paquete(socket_conexion_kernel_memory);

    if (list_size(respuesta) < 2) {
        log_error(logger, "Respuesta incompleta al solicitar el segmento %d", segmento);
        list_destroy_and_destroy_elements(respuesta, free);
        return -1;
    }

    int base_segmento = *(int*)list_get(respuesta, 0);
    int limite_segmento = *(int*)list_get(respuesta, 1);

    list_destroy_and_destroy_elements(respuesta, free);

    if (base_segmento >= 0 && desplazamiento + tam_a_leer_o_escribir <= limite_segmento) {
        return base_segmento + desplazamiento;
    }

    log_error(logger, "#SEGMENT FAULT");
    motivo_de_interrupcion = INTERRUPT_SEG_FAULT;

    return -1;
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

