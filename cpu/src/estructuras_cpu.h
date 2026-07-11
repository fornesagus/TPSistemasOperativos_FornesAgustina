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

//==============================================
// typedef struct {
//     char* nombre;
//     t_list* tokens;
//     instruccionCPU_code opcode;
//     t_operando operandos[2];
//     t_exec_fn funcion;


// } t_instruccion;
// typedef void (*t_exec_fn)(t_instruccion*);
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

/*typedef struct 
{
    int ip;
    int puerto;
    int tamanio;
}stick;

No serviria con esto de info_server pero lo dejo porlas*/

typedef struct {
    int id;             // NUEVO: sin id no podemos loguear ni debuggear cuál stick es cuál
    char* ip;           
    char* puerto;        
    int socket_conexion;   // -1 si no está conectado
    bool activo;
    int tamanio;
    int base;
} info_server; //Cambiar nombre¿


#endif