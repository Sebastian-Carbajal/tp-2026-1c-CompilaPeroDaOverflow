#ifndef CONTEXTO_H
#define CONTEXTO_H

#include "registros.h"

typedef struct {

    int pid;

    t_registros registros;

} t_contexto_ejecucion;

#endif