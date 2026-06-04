#ifndef MEMORY_STICK_OPERACIONES_H
#define MEMORY_STICK_OPERACIONES_H

#include <utils/conexion.h>
#include <utils/protocolo.h>
#include <commons/log.h>
#include "memory_stick_main.h"

void *atender_cliente(void *args);
//Despues voy a agregar lo de lectura y escritura aca

void *atender_kernel_memory(void *arg);
#endif