#ifndef CONTEXTO_H
#define CONTEXTO_H

#include "registros.h"

typedef struct {

    int pid;

    t_registros registros;

} t_contexto_ejecucion;

t_contexto_ejecucion solicitar_contexto(int socket_memoria, int pid);

void actualizar_contexto(int socket_memoria, t_contexto_ejecucion* contexto);

#endif