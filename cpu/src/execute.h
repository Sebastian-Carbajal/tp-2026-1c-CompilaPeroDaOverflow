#ifndef EXECUTE_H
#define EXECUTE_H

#include <stdbool.h>
#include "registros.h"
#include "instrucciones.h"
#include <commons/collections/list.h>

bool execute(
    t_instruccion* instruccion,
    t_registros* registros,
    int socket_kernel,
    int socket_memoria,
    int socket_memory_stick,
    int pid,
    uint32_t tam_max_segmento,
    t_list* tabla_segmentos
);

#endif