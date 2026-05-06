#include "proceso.h"
#include "scheduler_main.h"

char* estado_a_string(p_estados estado) {
    switch(estado) {
        case NEW: return "NEW";
        case READY: return "READY";
        case EXEC: return "EXEC";
        case BLOCK: return "BLOCK";
        case SUSP_BLOCK: return "SUSP_BLOCK";
        case SUSP_READY: return "SUSP_READY";
        case EXIT: return "EXIT";
        default: return "DESCONOCIDO";
    }
    }

void cambiar_estado(t_proceso* proceso, p_estados nuevo_estado) {
    log_info(logger_planif, "## (%d) Pasa del estado %s al estado %s", 
             proceso->pid,
             estado_a_string(proceso->estadoProceso),
             estado_a_string(nuevo_estado));
    proceso->estadoProceso = nuevo_estado;
}

int   buscar_posicion(t_list* cola, int pid) { ... }
t_proceso* crear_proceso(char* path, int prioridad) { ... }

