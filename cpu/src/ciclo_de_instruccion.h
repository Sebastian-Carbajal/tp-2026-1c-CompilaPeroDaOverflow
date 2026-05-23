#ifndef CICLO_DE_INSTRUCCION_H_
#define CICLO_DE_INSTRUCCION_H_

#include "registros.h"

#define MAX_LOG_PARAMS 256

void ciclo_instruccion(
    int socket_kernel,
    int socket_memoria,
    int pid,
    t_registros* registros
);

#endif