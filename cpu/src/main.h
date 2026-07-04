#ifndef MAIN_H
#define MAIN_H

#include <stdlib.h>
#include <string.h>
#include <commons/log.h>
#include <commons/config.h>

#define cant_minima_de_parametros_CPU 3
#define error_de_conexion "Error al conectarse con Kernel o Kernel Memoria"

extern t_log* logger;
extern t_config* config;

int recibir_pid(int socket);

#endif