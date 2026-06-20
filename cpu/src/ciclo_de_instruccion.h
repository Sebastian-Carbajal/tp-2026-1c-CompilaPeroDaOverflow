#ifndef CICLO_DE_INSTRUCCION_H
#define CICLO_DE_INSTRUCCION_H

#include "registros.h"
#include <commons/collections/list.h>

#define MAX_LOG_PARAMS 256

void ciclo_instruccion(
    int socket_kernel, 
    int socket_memoria, 
    int socket_memory_stick, 
    int pid, 
    int id_cpu,
    t_registros* registros, 
    uint32_t tam_max_segmento,
    t_list* tabla_segmentos 
);

#endif