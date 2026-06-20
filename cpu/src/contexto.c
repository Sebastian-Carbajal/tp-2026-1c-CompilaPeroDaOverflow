#include "contexto.h"
#include "registros.h"
#include "mmu.h"
#include <utils/serializacion.h>
#include <utils/protocolo.h>


t_contexto_ejecucion solicitar_contexto(int socket_memoria, int pid){

    t_contexto_ejecucion contexto;

    contexto.pid = pid;

    inicializar_registros(&contexto.registros);

    return contexto;
    
}

void actualizar_contexto(
    int socket_memoria,
    t_contexto_ejecucion* contexto
);

//TODO