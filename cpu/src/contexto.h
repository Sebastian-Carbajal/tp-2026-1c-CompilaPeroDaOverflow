#ifndef CONTEXTO_H
#define CONTEXTO_H

#include <stdint.h>
#include <commons/collections/list.h>
#include "registros.h"
#include "mmu.h"

typedef struct {
    int pid;
    t_registros registros;
    t_list* tabla_segmentos; 
} t_contexto_ejecucion;

t_contexto_ejecucion solicitar_contexto(int socket_memoria, int pid);

void actualizar_contexto(int socket_memoria, t_contexto_ejecucion* contexto);


#endif