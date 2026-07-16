#ifndef ESTRUCTURAS_H
#define ESTRUCTURAS_H

typedef enum
{
    INSTRUCCION_NOOP,
    INSTRUCCION_SET,
    INSTRUCCION_MOV_IN,
    INSTRUCCION_MOV_OUT,
    INSTRUCCION_SUM,
    INSTRUCCION_SUB,
    INSTRUCCION_JNZ,
    INSTRUCCION_COPY_MEM,
    INSTRUCCION_MUTEX_CREATE,
    INSTRUCCION_MUTEX_LOCK,
    INSTRUCCION_MUTEX_UNLOCK,
    INSTRUCCION_MEM_ALLOC,
    INSTRUCCION_MEM_FREE,
    INSTRUCCION_SLEEP,
    INSTRUCCION_STDOUT,
    INSTRUCCION_STDIN,
    INSTRUCCION_INIT_PROC,
    INSTRUCCION_EXIT
} instruccionCPU_code;

typedef union {
    uint32_t entero;
    char* str;
} t_operando;
typedef struct t_instruccion t_instruccion;

typedef void (*t_exec_fn)(t_instruccion*);

struct t_instruccion {
    char* nombre;
    t_list* tokens;
    instruccionCPU_code opcode;
    t_operando operandos[2];
    t_exec_fn funcion;
};

typedef struct
{
    int base;
    int limite;
}segment;

typedef struct
{
    void* registro;
    int tam;
}instruccion_mov_in;

typedef struct {
    int id;
    char* ip;           
    char* puerto;        
    int socket_conexion;
    bool activo;
    int size;
    int base_fisica;
} t_memory_stick;

typedef enum {
    REGISTRO_INVALIDO = 0,
    REGISTRO_8_BITS = 1,
    REGISTRO_32_BITS = 4
} t_tamanio_registro;


#endif