
#ifndef CONEXION_H
#define CONEXION_H

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <unistd.h>
#include <netdb.h>
#include <errno.h>
#include <sys/socket.h>
#include <commons/log.h>
#include <commons/config.h>


typedef enum {
    MODULE_KERNEL_MEMORY,
    MODULE_KERNEL_SCHEDULER,
    MODULE_CPU,
    MODULE_IO,
    MODULE_SWAP,
    MODULE_MEMORY_STICK
} module_type; //si se modifica este enum, modificar también el array de nombres en la función handshake_servidor


int iniciar_servidor(t_log *logger, const char *name, char *ip, char *puerto);

int crear_conexion(char* ip, char* puerto, t_log* logger);

// Acepta la primera conexión entrante en el socket servidor.
int esperar_cliente(int socket_servidor, t_log* logger);

// Cierra el descriptor del socket cliente.
void liberar_conexion(int socket_cliente);


// Cierra recursos del programa: logger, config y la conexión.
void terminar_programa(int conexion, t_log *logger, t_config *config);

int levantar_conexion_como_cliente(char* ip, char* puerto, t_log* logger);

//Envia un handshake al servidor con su tipo de módulo y espera la respuesta de confirmación. Devuelve 1 si el handshake fue exitoso, 0 si fue rechazado por el servidor
// int handshake_cliente(module_type modulo, int conexion, t_log* logger);

int handshake_cliente(module_type modulo, int conexion, t_log* logger, char* nombre_servidor);
// Recibe el handshake del cliente, valida conexion en base a la lista de permitidos, retorna el módulo si es válido o -1 si no lo es.
int handshake_servidor(int socket_cliente, t_log* logger, int* modulos_permitidos, int cantidad);



char* get_nombre_modulo(int modulo);

void liberar_conexion(int socket);
#endif
