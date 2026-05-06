#ifndef UTILS_PROCESO_H_
#define UTILS_PROCESO_H_

typedef enum{
    NEW,
    READY,
    BLOCK,
    SUSP_BLOCK,
    SUSP_READY,
    EXEC,
    EXIT,
} p_estados;

typedef struct{
    p_estados estadoProceso;
    int prioridad;
    int pid;
}   t_proceso

char* estado_a_string(p_estados estado);
void  cambiar_estado(t_proceso* proceso, p_estados nuevo_estado);
int   buscar_posicion(t_list* cola, int pid);
t_proceso* crear_proceso(char* path, int prioridad);

#endif