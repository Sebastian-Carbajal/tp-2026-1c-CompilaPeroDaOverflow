#include "contexto.h"

t_contexto_ejecucion solicitar_contexto(
    int socket_memoria,
    int pid
);

void actualizar_contexto(
    int socket_memoria,
    t_contexto_ejecucion* contexto
);

//TODO