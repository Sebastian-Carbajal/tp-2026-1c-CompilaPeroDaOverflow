#ifndef MEMORY_STICK_H_
#define MEMORY_STICK_H_

#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <stdint.h>
#include <commons/log.h>
#include <commons/config.h>
#include <utils/utils.h>

#define Cantidad_Minima_Parametros 3

extern t_log* logger_memory_stick;
extern t_config* config_memory_stick;
extern char* ip_kernel_memory;
extern char* puerto_kernel_memory;
extern void *memoria;
extern int tamanio_stick;
extern int memory_delay;

#endif