#include "instrucciones_cpu.h"

extern t_list* lista_de_sticks;

//==========================================================
//===============FUNCIONES DE EJECUCION=====================
//==========================================================
void fn_instruccion_NOOP(t_instruccion* instruccion) {
    // No hace nada
}

void fn_instruccion_SET(t_instruccion* instruccion) {
    char* nombre_registro = list_get(instruccion->tokens, 1);
    uint32_t valor = (uint32_t)strtoul(list_get(instruccion->tokens, 2), NULL, 10);

    if (!escribir_registro(nombre_registro, valor)) {
        log_error(logger, "No se pudo ejecutar SET sobre el registro %s", nombre_registro);
    }
}
void fn_instruccion_SUM(t_instruccion* instruccion) {
    char* nombre_destino = list_get(instruccion->tokens, 1);
    char* nombre_origen = list_get(instruccion->tokens, 2);
    uint32_t valor_destino;
    uint32_t valor_origen;

    if (!leer_registro(nombre_destino, &valor_destino) || !leer_registro(nombre_origen, &valor_origen)) return;

    if (!escribir_registro(nombre_destino, valor_destino + valor_origen)) {
        log_error(logger, "No se pudo guardar el resultado de SUM en %s", nombre_destino);
    }
}
void fn_instruccion_SUB(t_instruccion* instruccion) {
    char* nombre_destino = list_get(instruccion->tokens, 1);
    char* nombre_origen = list_get(instruccion->tokens, 2);
    uint32_t valor_destino;
    uint32_t valor_origen;

    if (!leer_registro(nombre_destino, &valor_destino) || !leer_registro(nombre_origen, &valor_origen)) return;

    if (!escribir_registro(nombre_destino, valor_destino - valor_origen)) {
        log_error(logger, "No se pudo guardar el resultado de SUB en %s", nombre_destino);
    }
}


void fn_instruccion_JNZ(t_instruccion* instruccion) {
    char* nombre_registro = list_get(instruccion->tokens, 1);
    uint32_t numero_instruccion = (uint32_t)strtoul(list_get(instruccion->tokens, 2), NULL, 10);
    uint32_t valor_registro;

    if (!leer_registro(nombre_registro, &valor_registro)) return;

    if (valor_registro != 0) {
        escribir_registro("PC", numero_instruccion);
    }
}

void fn_instruccion_COPY_MEM(t_instruccion* instruccion) {
    char* nombre_registro_tamanio = list_get(instruccion->tokens, 1);
    uint32_t tamanio;

    if (!leer_registro(nombre_registro_tamanio, &tamanio)) return;
    if (tamanio == 0) return;

    int direccion_fisica_SI = mmu((int)g_contexto_ejecucion->SI, (int)tamanio);
    if (direccion_fisica_SI < 0) return;

    int direccion_fisica_DI = mmu((int)g_contexto_ejecucion->DI, (int)tamanio);
    if (direccion_fisica_DI < 0) return;

    void* buffer_datos = malloc(tamanio);

    if (buffer_datos == NULL) {
        log_error(logger, "No se pudo reservar memoria para COPY_MEM");
        return;
    }

    if (read_memory(direccion_fisica_SI, (int)tamanio, buffer_datos) != 0) {
        free(buffer_datos);
        return;
    }

    if (write_memory(direccion_fisica_DI, (int)tamanio, buffer_datos) != 0) {
        free(buffer_datos);
        return;
    }

    free(buffer_datos);
}

void fn_instruccion_MOVE_IN(t_instruccion* instruccion) {
    char* nombre_registro = list_get(instruccion->tokens, 1);
    t_tamanio_registro tamanio = obtener_tamanio_registro(nombre_registro);
    void* registro_destino = NULL;

    if (tamanio == REGISTRO_8_BITS) registro_destino = obtener_registro_8_bits(nombre_registro);
    if (tamanio == REGISTRO_32_BITS) registro_destino = obtener_registro_32_bits(nombre_registro);

    if (registro_destino == NULL) {
        log_error(logger, "Registro no reconocido en MOV_IN: %s", nombre_registro);
        return;
    }

    int direccion_fisica = mmu((int)g_contexto_ejecucion->SI, (int)tamanio);
    if (direccion_fisica < 0) return;

    if (read_memory(direccion_fisica, (int)tamanio, registro_destino) != 0) {
        log_error(logger, "PID: %d - MOV_IN fallido", g_pid_actual);
        return;
    }

    uint32_t valor = tamanio == REGISTRO_8_BITS ? *(uint8_t*)registro_destino : *(uint32_t*)registro_destino;

    log_info(logger, "PID: %d - Acción: LEER - Dirección Física: %d - Valor: %u", g_pid_actual, direccion_fisica, valor);
}

void fn_instruccion_MOVE_OUT(t_instruccion* instruccion) {
    char* nombre_registro = list_get(instruccion->tokens, 1);
    t_tamanio_registro tamanio = obtener_tamanio_registro(nombre_registro);
    void* registro_origen = NULL;

    if (tamanio == REGISTRO_8_BITS) registro_origen = obtener_registro_8_bits(nombre_registro);
    if (tamanio == REGISTRO_32_BITS) registro_origen = obtener_registro_32_bits(nombre_registro);

    if (registro_origen == NULL) {
        log_error(logger, "Registro no reconocido en MOV_OUT: %s", nombre_registro);
        return;
    }

    int direccion_fisica = mmu((int)g_contexto_ejecucion->DI, (int)tamanio);
    if (direccion_fisica < 0) return;

    if (write_memory(direccion_fisica, (int)tamanio, registro_origen) != 0) {
        log_error(logger, "PID: %d - Error escribiendo en dirección física %d", g_pid_actual, direccion_fisica);
        return;
    }

    uint32_t valor = tamanio == REGISTRO_8_BITS ? *(uint8_t*)registro_origen : *(uint32_t*)registro_origen;

    log_info(logger, "PID: %d - Acción: ESCRIBIR - Dirección Física: %d - Valor: %u", g_pid_actual, direccion_fisica, valor);
}