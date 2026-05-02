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