#ifndef CPU_SCHEDULER_H
#define CPU_SCHEDULER_H

#include <commons/collections/list.h>
#include <stdbool.h>

typedef enum {
    CPU_LIBRE,
    CPU_OCUPADA
} t_estado_cpu;

typedef struct {
    int id;
    int socket;
    int socket_interrupt;
    t_estado_cpu estado;
} t_cpu_scheduler;

t_cpu_scheduler* crear_cpu(int id, int socket);
t_cpu_scheduler* buscar_cpu_por_id(int id);
t_cpu_scheduler* buscar_cpu_libre(void);
bool hay_cpu_libre(void);
void liberar_cpu(int id_cpu);
void desalojar_todas_las_cpus(void);

#endif