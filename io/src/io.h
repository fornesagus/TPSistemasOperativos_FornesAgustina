#ifndef IO_H
#define IO_H

#include <stdio.h>
#include <stdlib.h>
#include <commons/log.h>
#include <commons/config.h>
#include <conexion.h>   

// Estructura global (opcional pero útil)
typedef struct {
    t_log* logger;
    t_config* config;
    int conexion_kernel;
} t_io;

#endif