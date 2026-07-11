#ifndef CORTO_PLAZO_H
#define CORTO_PLAZO_H

#include <utils/proceso.h>
#include <utils/conexion.h>
#include <commons/collections/list.h>
#include "cpu_scheduler.h"

void* planificador_corto_plazo(void* arg);
t_proceso *sacar_proceso_por_algoritmo(t_list* lista, char** algoritmo);
typedef struct {
    t_proceso* proceso;
    t_cpu_scheduler* cpu;
    int racha;
} t_args_timer;

#endif