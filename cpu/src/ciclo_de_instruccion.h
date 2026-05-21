#ifndef CICLO_DE_INSTRUCCION_H_
#define CICLO_DE_INSTRUCCION_H_

#include "registros.h"

void ciclo_instruccion(
    int socket_kernel,
    int socket_memoria,
    int pid,
    t_registros* registros
);

#endif