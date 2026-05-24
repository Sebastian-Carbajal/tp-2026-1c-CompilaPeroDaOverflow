#include "planificador_largo_plazo.h"
#include "../scheduler_main.h"
#include <utils/proceso.h>
#include <utils/serializacion.h>
#include <utils/protocolo.h>
#include <pthread.h>

void crear_proceso_en_memoria(t_proceso* proceso) {
    if(socket_memoria_global == -1) {
        log_error(logger_scheduler, "No hay conexión con Kernel Memory para crear proceso %d", proceso->pid);
        return;
    }
    
    t_paquete* paquete = crear_paquete(CREAR_PROCESO);
    agregar_a_paquete(paquete, &proceso->pid, sizeof(int));
    int path_len = strlen(proceso->path) + 1;
    agregar_a_paquete(paquete, &path_len, sizeof(int));
    agregar_a_paquete(paquete, proceso->path, path_len);
    enviar_paquete(paquete, socket_memoria_global);
    eliminar_paquete(paquete);
    
    log_info(logger_scheduler, "Proceso %d enviado a Kernel Memory con path: %s", proceso->pid, proceso->path);
}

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