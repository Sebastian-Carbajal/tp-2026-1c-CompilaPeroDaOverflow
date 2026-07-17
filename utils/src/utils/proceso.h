#ifndef UTILS_PROCESO_H_
#define UTILS_PROCESO_H_

#include <commons/log.h>
#include <commons/collections/list.h>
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
    long long timestamp_suspension;  // ms desde epoch al entrar a SUSP (para desempate)
    int racha_ejecucion;
    int id_bloqueo;
    int io_toca_memoria;  // 1 si está bloqueado por STDIN/STDOUT (no suspender); 0 si no
}   t_proceso;


extern int contador_pid;

char* estado_a_string(p_estados estado);
void  cambiar_estado(t_proceso* proceso, p_estados nuevo_estado, t_log* logger_scheduler);
int   buscar_posicion(t_list* cola, int pid);
t_proceso* crear_proceso(char* path, int prioridad, t_log* logger_scheduler);
int generar_pid_unico();

#endif