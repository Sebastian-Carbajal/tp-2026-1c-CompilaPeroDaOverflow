#include "planificador_corto_plazo.h"
#include "../scheduler_main.h"
#include <utils/proceso.h>
#include <unistd.h>
#include <pthread.h>

void* timer_quantum(void* arg) {
    t_proceso* proceso_en_exec = (t_proceso*)arg;
    int quantum_ms = config_get_int_value(config_scheduler, "RR_QUANTUM");
    

    usleep(quantum_ms * 1000); 
    

    pthread_mutex_lock(&mutex_exec);
    int pos = buscar_posicion(cola_exec, proceso_en_exec->pid);
    if(pos != -1) {
        log_info(logger_scheduler, "Enviando interrupción por fin de quantum al proceso %d", proceso_en_exec->pid);
        
    }
    pthread_mutex_unlock(&mutex_exec);

    return NULL;
}

void* planificador_corto_plazo(void* arg) {
    char* algoritmo_planificacion = config_get_string_value(config_scheduler, "PLANIFICATION_ALGORITHM");

    while (1) {
        pthread_mutex_lock(&mutex_ready);
        while(list_is_empty(cola_ready) || !list_is_empty(cola_exec)) {
            pthread_cond_wait(&cond_corto_plazo, &mutex_ready);
        }

        t_proceso* proceso = sacar_proceso_por_algoritmo(cola_ready, algoritmo_planificacion);
        pthread_mutex_unlock(&mutex_ready);

        if(proceso != NULL) {
            pthread_mutex_lock(&mutex_exec);
            cambiar_estado(proceso, EXEC, logger_scheduler);
            list_add(cola_exec, proceso);
            
            if(socket_cpu_global != -1) {
                enviar_datos(socket_cpu_global, &proceso->pid, sizeof(int));
                log_info(logger_scheduler, "PID %d enviado a CPU", proceso->pid);
            } else {
                log_warning(logger_scheduler, "No hay CPU conectada para enviar PID %d", proceso->pid);
            }
            
            pthread_mutex_unlock(&mutex_exec);

            if(strcmp(algoritmo_planificacion, "RR") == 0) {
                pthread_t hilo_timer;
                pthread_create(&hilo_timer, NULL, timer_quantum, proceso);
                pthread_detach(hilo_timer);
            }
        }
    }
    return NULL;
}

t_proceso *sacar_proceso_por_algoritmo(t_list* lista, char* algoritmo) {
    if (strcmp(algoritmo, "FIFO") == 0 || strcmp(algoritmo, "RR") == 0) {
        return list_remove(lista, 0); // saca el primer proceso
    } else if (strcmp(algoritmo, "CMN") == 0) {
    }
    return NULL; 
}