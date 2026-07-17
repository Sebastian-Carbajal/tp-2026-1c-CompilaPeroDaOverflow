#include "proceso.h"

int contador_pid = 0;

char* estado_a_string(p_estados estado) {
    switch(estado) {
        case NEW: return "NEW";
        case READY: return "READY";
        case EXEC: return "EXEC";
        case BLOCK: return "BLOCK";
        case SUSP_BLOCK: return "SUSP_BLOCK";
        case SUSP_READY: return "SUSP_READY";
        case ESTADO_EXIT: return "EXIT";
        default: return "DESCONOCIDO";
    }
    }

void cambiar_estado(t_proceso* proceso, p_estados nuevo_estado, t_log* logger_scheduler) {
    log_info(logger_scheduler, "## (%d) Pasa del estado %s al estado %s", 
             proceso->pid,
             estado_a_string(proceso->estadoProceso),
             estado_a_string(nuevo_estado));
    proceso->estadoProceso = nuevo_estado;
}

int   buscar_posicion(t_list* cola, int pid) {
     for (int i = 0; i < list_size(cola); i++) {
        t_proceso* proceso = list_get(cola, i);
        if (proceso->pid == pid) {
            return i;
        }
    }
    return -1; // no encontrado
}

t_proceso* crear_proceso(char* path, int prioridad, t_log* logger_scheduler) {

    t_proceso* proceso = malloc(sizeof(t_proceso));

    proceso->pid = generar_pid_unico();

    proceso->path = strdup(path);
    proceso->prioridad = prioridad;
    proceso->prioridad_original = prioridad;
    proceso->estadoProceso = NEW;
    proceso->timestamp_suspension = 0;
    proceso->racha_ejecucion = 0;
    proceso->id_bloqueo = 0;
    proceso->io_toca_memoria = 0;

    log_info(logger_scheduler, "## (%d) Se crea el proceso - Estado: NEW", proceso->pid);
    return proceso;
    }

int generar_pid_unico(){
    int pid_unico = contador_pid;
    contador_pid++;

    return pid_unico;
}

