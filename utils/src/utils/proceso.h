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
    char *path;
}   t_proceso;

extern static int contador_pid = 0;

char* estado_a_string(p_estados estado);
void  cambiar_estado(t_proceso* proceso, p_estados nuevo_estado, t_log* logger_scheduler);
int   buscar_posicion(t_list* cola, int pid);
t_proceso* crear_proceso(char* path, int prioridad);
int generar_pid_unico();

#endif