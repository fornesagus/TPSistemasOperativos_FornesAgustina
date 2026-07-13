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
        
    }
    registro = NULL;
    programCounter = NULL;
}

void fn_instruccion_COPY_MEM(t_instruccion* instruccion)
{
    int direccion_fisica_SI;
    int direccion_fisica_DI;
    uint32_t tamanio;

    char* registroInvolucrado = list_get(instruccion->tokens, 1);

    if (tipoDeRegistro(registroInvolucrado) == 1) {
        uint8_t* reg = registro_16bits_involucrado(registroInvolucrado);
        tamanio = *reg;
    }
    else if (tipoDeRegistro(registroInvolucrado) == 2) {
        uint32_t* reg = registro_32bits_involucrado(registroInvolucrado);
        tamanio = *reg;
    }
    else {
        log_error(logger, "No se reconoció el tipo de registro.");
        return;
    }

    uint32_t* registroSI = registro_32bits_involucrado("SI");
    uint32_t* registroDI = registro_32bits_involucrado("DI");

    direccion_fisica_SI = mmu(*registroSI, tamanio);
    direccion_fisica_DI = mmu(*registroDI, tamanio);

    void* buffer_datos = malloc(tamanio);

    if (buffer_datos == NULL) {
        log_error(logger, "No se pudo reservar memoria.");
        return;
    }

    if (read_memory(direccion_fisica_SI, tamanio, buffer_datos) != 0) {
        free(buffer_datos);
        return;
    }

    if (write_memory(direccion_fisica_DI, tamanio, buffer_datos) != 0) {
        free(buffer_datos);
        return;
    }

    free(buffer_datos);
}

void fn_instruccion_MOVE_IN(t_instruccion* instruccion)
{
    int direccion_fisica;
    void* parametro;
    int tam;
    uint32_t valor;

    char* registroInvolucrado = list_get(instruccion->tokens, 1);

    if (tipoDeRegistro(registroInvolucrado) == 1) {
        parametro = registro_16bits_involucrado(registroInvolucrado);
        tam = 1;
    }
    else if (tipoDeRegistro(registroInvolucrado) == 2) {
        parametro = registro_32bits_involucrado(registroInvolucrado);
        tam = 4;
    }
    else {
        log_warning(logger, "--REGISTRO NO ENCONTRADO--");
        return;
    }

    uint32_t* registroSI = registro_32bits_involucrado("SI");

    direccion_fisica = mmu(*registroSI, tam);

    if (read_memory(direccion_fisica, tam, parametro) != 0) {
        log_info(logger, "PID: <%d> - MOVE_IN: FAIL", g_pid_actual);
        return;
    }

    if (tam == 1)
        valor = *(uint8_t *)parametro;
    else
        valor = *(uint32_t *)parametro;

    log_info(
        logger,
        "PID: <%d> - Acción: <LEER> - Dirección Física: <%d> - Valor: <%u>",
        g_pid_actual,
        direccion_fisica,
        valor
    );
}

void fn_instruccion_MOVE_OUT(t_instruccion* instruccion)
{
    int direccion_fisica;
    void *parametro;
    int tam;
    int resultado;

    char *registroInvolucrado = list_get(instruccion->tokens, 1);

    if (tipoDeRegistro(registroInvolucrado) == 1) {
        parametro = registro_16bits_involucrado(registroInvolucrado);
        tam = 1;
    }
    else if (tipoDeRegistro(registroInvolucrado) == 2) {
        parametro = registro_32bits_involucrado(registroInvolucrado);
        tam = 4;
    }
    else {
        log_error(logger, "Registro no reconocido");
        return;
    }

    uint32_t *registroDI = registro_32bits_involucrado("DI");

    direccion_fisica = mmu(*registroDI, tam);

    resultado = write_memory(
        direccion_fisica,
        tam,
        parametro
    );

    if (resultado != 0) {
        log_error(
            logger,
            "PID: <%d> - Error escribiendo en Memory Stick - Dirección Física: <%d>",
            g_pid_actual,
            direccion_fisica
        );
        return;
    }

    uint32_t valor;

    if (tam == 1)
        valor = *(uint8_t *)parametro;
    else
        valor = *(uint32_t *)parametro;

    log_info(
        logger,
        "PID: <%d> - Acción: <ESCRIBIR> - Dirección Física: <%d> - Valor: <%u>",
        g_pid_actual,
        direccion_fisica,
        valor
    );
}