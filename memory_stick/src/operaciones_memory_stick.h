#ifndef MEMORY_STICK_OPERACIONES_H
#define MEMORY_STICK_OPERACIONES_H

#include <utils/conexion.h>
#include <utils/protocolo.h>
#include <commons/log.h>
#include "memory_stick_main.h"

extern pthread_mutex_t mutex_memoria_fisica;
void *atender_cliente(void *args);
//Despues voy a agregar lo de lectura y escritura aca

void *atender_kernel_memory(void *arg);
void procesar_peticiones(int socket_cliente, t_tipo_modulo modulo);
#endif