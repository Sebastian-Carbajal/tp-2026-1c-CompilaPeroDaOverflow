#include "planificador_corto_plazo.h"
#include "../scheduler_main.h"
#include <utils/proceso.h>

void* planificador_corto_plazo(void* arg) {
    while (1) {
        pthread_mutex_lock(&mutex_ready);
        while(list_is_empty(cola_ready) || !hay_cpu_libre()) {
            pthread_cond_wait(&cond_corto_plazo, &mutex_ready);
        }

        t_proceso* proceso = sacar_proceso_por_algoritmo(cola_ready, algoritmo_planificacion);
        pthread_mutex_unlock(&mutex_ready);

        pthread_mutex_lock(&mutex_exec);
        cambiar_estado(proceso, EXEC, logger_scheduler);
        asignar_proceso_a_cpu(proceso);
        pthread_mutex_unlock(&mutex_exec);
    }
    return NULL;
}

t_proceso *sacar_proceso_por_algoritmo(t_list* lista, char* algoritmo) {
    if (strcmp(algoritmo, "FIFO") == 0 || strcmp(algoritmo, "RR") == 0) {
        return list_remove(lista, 0); // saca el primer proceso
    } else if (strcmp(algoritmo, "CMN") == 0) {

        //CHECKEAR LOGICA ACA
        
    }

    return NULL; 
}