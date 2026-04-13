
#ifndef CONEXION_H
#define CONEXION_H

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <unistd.h>
#include <netdb.h>
#include <sys/socket.h>
#include <commons/log.h>
#include <commons/config.h>

int iniciar_servidor(t_log *logger, const char *name, char *ip, char *puerto);

int crear_conexion(char* ip, char* puerto, t_log* logger);

// Acepta la primera conexión entrante en el socket servidor.
int esperar_cliente(int socket_servidor, t_log* logger);

// Cierra el descriptor del socket cliente.
void liberar_conexion(int socket_cliente);


// Cierra recursos del programa: logger, config y la conexión.
void terminar_programa(int conexion, t_log *logger, t_config *config);

int levantar_conexion_como_cliente(char* ip, char* puerto, t_log* logger);

int handshake_servidor(int socket_cliente, t_log* logger, int* modulos_permitidos, int cantidad)

int32_t handshake_servidor(int socket_cliente, t_log* logger);

#endif
