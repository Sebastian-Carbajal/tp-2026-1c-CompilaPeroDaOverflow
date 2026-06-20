#ifndef HILO_CPU_H
#define HILO_CPU_H

#include <utils/protocolo.h>
#include "../planificadores/cpu_scheduler.h"


void* atender_conexion_cpu(void* arg);
char* motivo_a_string(t_motivo_resultado_cpu motivo);

#endif