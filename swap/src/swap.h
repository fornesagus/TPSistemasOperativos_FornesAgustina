#ifndef SWAP_H
#define SWAP_H
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <commons/log.h>
#include <commons/config.h>
#include "conexion.h"
#include "protocolo.h"

void* leer_bloque(void* args);
void* escribir_bloque(void* args);

#endif