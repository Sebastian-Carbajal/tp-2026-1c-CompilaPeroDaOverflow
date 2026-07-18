#include "planificador_largo_plazo.h"
#include "../scheduler_main.h"
#include "../mutex_scheduler.h"
#include <utils/proceso.h>
#include <utils/serializacion.h>
#include <utils/protocolo.h>
#include <pthread.h>

void crear_proceso_en_memoria(t_proceso* proceso) {
    if(socket_memoria_global == -1) {
        log_error(logger_scheduler, "No hay conexión con Kernel Memory para crear proceso %d", proceso->pid);
        return;
    }

    pthread_mutex_lock(&mutex_peticiones_memoria);
    t_paquete* paquete = crear_paquete(CREAR_PROCESO);
    agregar_a_paquete(paquete, &proceso->pid, sizeof(int));
    int path_len = strlen(proceso->path) + 1;
    agregar_a_paquete(paquete, &path_len, sizeof(int));
    agregar_a_paquete(paquete, proceso->path, path_len);
    enviar_paquete(paquete, socket_memoria_global);
    eliminar_paquete(paquete);

    // Leer la respuesta OK del KM (si no, descuadra la próxima petición)
    recibir_operacion(socket_memoria_global);
    int size; void* b = recibir_buffer(&size, socket_memoria_global); free(b);
    pthread_mutex_unlock(&mutex_peticiones_memoria);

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


        cambiar_estado(proceso, READY, logger_scheduler);

        agregar_a_cola_ready(proceso);

    }
    return NULL;
}