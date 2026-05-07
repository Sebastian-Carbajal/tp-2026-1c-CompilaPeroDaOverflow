#include "planificador_largo_plazo.h"
#include "../scheduler_main.h"
#include <utils/proceso.h>

void* planificador_largo_plazo(void* arg) {
    while (1) {
        pthread_mutex_lock(&mutex_new);
        while (list_is_empty(cola_new)) {
            pthread_cond_wait(&cond_largo_plazo, &mutex_new);
        }
        t_proceso* proceso = list_remove(cola_new, 0);
        pthread_mutex_unlock(&mutex_new);

        // pedir a Kernel Memory que inicialice el proceso
        crear_proceso_en_memoria(proceso);

        pthread_mutex_lock(&mutex_ready);

        cambiar_estado(proceso, READY, logger_scheduler);
        list_add(cola_ready, proceso);

        pthread_mutex_unlock(&mutex_ready);

        pthread_cond_signal(&cond_corto_plazo);

    }
}