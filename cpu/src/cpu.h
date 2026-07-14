#ifndef CPU_H
#define CPU_H

#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <string.h>
#include <pthread.h>

// commons
#include <commons/log.h>
#include <commons/config.h>
#include <commons/collections/list.h>


#include "conexion.h"
#include "protocolo.h"
#include <semaphore.h>
#include <math.h>
#include "funciones_cpu.h"
#include "conexiones_a_modulos.h"
#include "ciclo_de_instruccion.h"
#include "funciones_cpu.h"
#include "instrucciones_cpu.h"
#include "sycall_cpu.h"

extern t_list* lista_sticks;
extern pthread_mutex_t mutex_aceptar_dispatch;
#endif