#ifndef UTILS_PROCESO_H_
#define UTILS_PROCESO_H_

#include <commons/log.h>
#include <utils/utils.h>


typedef enum{
    NEW,
    READY,
    BLOCK,
    SUSP_BLOCK,
    SUSP_READY,
    EXEC,
    ESTADO_EXIT,
} p_estados;

typedef struct{
    int pid;
    p_estados estadoProceso;
    int prioridad;
    int prioridad_original;
    char *path;
}   t_proceso;

typedef struct {
    int nivel_prioridad;
    char* algoritmo;
    t_list* procesos_ready;
    pthread_mutex_t mutex_cola;
} t_cola_multinivel;

extern int contador_pid;

char* estado_a_string(p_estados estado);
void  cambiar_estado(t_proceso* proceso, p_estados nuevo_estado, t_log* logger_scheduler);
int   buscar_posicion(t_list* cola, int pid);
t_proceso* crear_proceso(char* path, int prioridad, t_log* logger_scheduler);
int generar_pid_unico();

#endif