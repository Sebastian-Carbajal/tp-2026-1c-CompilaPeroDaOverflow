#ifndef CONEXION_CON_IO_H
#define CONEXION_CON_IO_H

#include <commons/log.h>
#include <utils/utils.h>
#include <utils/protocolo.h>
#include <utils/conexion.h>
#include <utils/serializacion.h>
#include <commons/collections/dictionary.h>
#include "../scheduler_main.h"

void* atender_conexion_io(void* arg);

#endif
