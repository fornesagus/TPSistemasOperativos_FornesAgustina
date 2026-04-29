#ifndef PROTOCOLO_H
#define PROTOCOLO_H

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include "commons/collections/list.h"
#include "commons/log.h"
#include "commons/string.h"
#include <sys/socket.h>



typedef enum
{
    MENSAJE,
    PAQUETE
} op_code;

typedef struct
{
    int size;
    void* stream;
} t_buffer;


typedef struct
{
    op_code codigo_operacion;
    t_buffer* buffer;
} t_paquete;


// ---------- funciones básicas ----------

// Lee el código de operación del socket.
int recibir_operacion(int socket_cliente);

// Crea un buffer vacío.
t_buffer* crear_buffer();

// Crea un paquete con código y buffer.
t_paquete* crear_paquete(op_code cod_op, t_buffer* buffer);

// Agrega un valor al paquete.

void agregar_a_paquete(t_paquete* paquete, void* valor, int tamanio);

// Recibe un buffer completo desde el socket.
t_buffer* recibir_buffer(int conexion);

// Serializa un paquete para envío.
void* serializar_paquete(t_paquete* paquete);

// Envía un paquete por socket.
void enviar_paquete(t_paquete* paquete, int conexion);

// Libera un buffer.
void destruir_buffer(t_buffer* buffer);

// Libera un paquete.
void destruir_paquete(t_paquete* paquete);

//Recibe un paquete completo desde el socket. Importante hacer despues de recibir el código de operación para saber qué tipo de paquete se espera recibir.
t_list* recibir_paquete(int socket_cliente);

#endif