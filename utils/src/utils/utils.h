#ifndef UTILS_H
#define UTILS_H

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <stdbool.h>
#include <sys/socket.h>
#include <netdb.h>
#include <commons/log.h>
#include <commons/config.h>
#include <commons/collections/list.h>
#include <commons/string.h>


//  ESTRUCTURAS

typedef struct {
    int size;
    void* stream;
} t_buffer;

typedef struct {
    int codigo_operacion;   //
    t_buffer* buffer;
} t_paquete;


// FUNCIONES DE CONEXIÓN Y SERIALIZACIÓN


int iniciar_servidor(char* puerto, t_log* un_log, char* msj_servidor);
int esperar_cliente(int socket_servidor, t_log* un_log, char* msj);
int crear_conexion(char* ip, char* puerto);
void liberar_conexion(int socket_cliente);

void enviar_mensaje(char* mensaje, int socket_cliente);
void* recibir_mensaje(int socket_cliente, t_log* logger);

t_paquete* crear_paquete(int cod_op);             
void crear_buffer(t_paquete* paquete);
void agregar_a_paquete(t_paquete* paquete, void* valor, int tamanio);
void* serializar_paquete(t_paquete* paquete, int bytes);
void enviar_paquete(t_paquete* paquete, int socket_cliente);
void eliminar_paquete(t_paquete* paquete);

void* recibir_buffer(int* size, int socket_cliente);
t_list* recibir_paquete(int socket_cliente);

int recibir_cod_op(int socket_conexion);
int enviar_cod_op(int socket_conexion, int cod_op);  


#endif
