#ifndef IO_H
#define IO_H

#include <stdio.h>
#include <stdlib.h>
#include <commons/log.h>
#include <commons/config.h>
#include "conexion.h"
#include "protocolo.h"

// Estructura global (opcional pero útil)
typedef struct {
    t_log* logger;
    t_config* config;
    int conexion_kernel;
} t_io;

enum {
    TIPO_IO_STDIN,
    TIPO_IO_STDOUT,
    TIPO_IO_SLEEP,
    // Agregar más operaciones de IO aquí
} type_io;

#endif