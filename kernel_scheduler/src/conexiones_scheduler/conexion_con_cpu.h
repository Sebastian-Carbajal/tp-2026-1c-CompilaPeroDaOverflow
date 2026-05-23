#ifndef HILO_CPU_H
#define HILO_CPU_H

#include <utils/protocolo.h>

typedef enum {
    CPU_LIBRE,
    CPU_OCUPADA
} cpu_estado;

typedef struct {
    int socket;
    int id;
    cpu_estado estado;
} t_cpu;

void* atender_conexion_cpu(void* arg);
char* motivo_a_string(t_motivo_resultado_cpu motivo);

#endif