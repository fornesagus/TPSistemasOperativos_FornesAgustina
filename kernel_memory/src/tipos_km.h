#ifndef tipos_km_H
#define tipos_km_H

typedef struct {
    int socket_conexion;
    int size_block;
    int size_total;
} t_swap;


typedef struct {
    int id_segmento;
    int id_proceso;
    int base_fisica;//direccion fisica global.
    int size;
}t_segmento;

typedef struct {
    //int PID; se supone que esta el la clave del diccionario, no hace falta que esté acá también, pero si se quiere poner no hay problema.
    char* path_instrucciones;
    t_exec_context* contexto_exec;
    t_list* segmentos; // Lista de t_segmentos, cada uno con base y size.
}t_pcb_memoria;

typedef struct {
    t_list* instrucciones; // Lista de instrucciones (char*)
    int cantidad;
} t_programa;

typedef struct {
    int id;
    int socket_conexion; //socket de conexión con el memory stick.
    int size_memoria; //cantidad de memoria total que tiene la memoria.
    int base_fisica; //direccion global de la memoria, es donde comienza el stick.
    
} t_memory_stick;

typedef struct {
    int cant_memory_sticks;
    int total_physical_memory;
    t_list* segmentos;
    t_list* lista_sticks; // Lista de t_memory_stick, cada uno con su id, socket de conexión, cantidad de memoria y dirección física global.
}t_physical_memory;

#endif