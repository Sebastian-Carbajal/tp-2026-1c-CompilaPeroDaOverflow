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

        pthread_mutex_lock(&mutex_ready);

        cambiar_estado(proceso, READY, logger_scheduler);

        if (strcmp(algoritmo_global, "CMN") == 0) {
            bool asignado = false;
            
            for (int i = 0; i < list_size(colas_multinivel); i++) {
                t_cola_multinivel* cola = list_get(colas_multinivel, i);
                
                if (cola->nivel_prioridad == proceso->prioridad) {
                    list_add(cola->procesos_ready, proceso);
                    asignado = true;
                    break; 
                }
            }

            if (!asignado) {
                log_error(logger_scheduler, "No existe cola para la prioridad %d del PID %d. Mandando a mayor prioridad.", proceso->prioridad, proceso->pid);
                t_cola_multinivel* cola_default = list_get(colas_multinivel, 0);
                list_add(cola_default->procesos_ready, proceso);
            }
        } else {

        list_add(cola_ready, proceso);
    }
        pthread_mutex_unlock(&mutex_ready);

        pthread_cond_signal(&cond_corto_plazo);

    }
    return NULL;
}