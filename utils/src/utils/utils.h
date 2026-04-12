
#ifndef UTILS_H
#define UTILS_H

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <netdb.h>
#include <sys/socket.h>
#include <commons/log.h>
#include <commons/config.h>

int iniciar_servidor(t_log *logger, const char *name, char *ip, char *puerto);

int crear_conexion(char* ip, char* puerto, t_log* logger);

int esperar_cliente(int socket_servidor, t_log* logger);

void liberar_conexion(int socket_cliente);


void terminar_programa(int conexion, t_log *logger, t_config *config);

int levantar_conexion_como_cliente(char* ip, char* puerto, t_log* logger);

void handshake_cliente(uint32_t handshake, int conexion, t_log* logger, char* nombre_servidor);

int32_t handshake_servidor(int socket_cliente, t_log* logger);

#endif
