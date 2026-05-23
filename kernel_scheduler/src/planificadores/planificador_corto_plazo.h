#ifndef CORTO_PLAZO_H
#define CORTO_PLAZO_H

#include <utils/proceso.h>

void* planificador_corto_plazo(void* arg);
t_proceso *sacar_proceso_por_algoritmo(t_list* lista, char* algoritmo);

#endif