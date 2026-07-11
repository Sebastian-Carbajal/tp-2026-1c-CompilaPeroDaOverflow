#include "planificador_corto_plazo.h"
#include "../scheduler_main.h"
#include <utils/proceso.h>
#include <unistd.h>
#include <pthread.h>


void devolver_a_ready(t_proceso* proceso) {
    if (strcmp(algoritmo_global, "CMN") == 0) {
        bool asignado = false;
        // Buscamos la cola de su prioridad
        for (int i = 0; i < list_size(colas_multinivel); i++) {
            t_cola_multinivel* cola = list_get(colas_multinivel, i);
            if (cola->nivel_prioridad == proceso->prioridad) {
                list_add(cola->procesos_ready, proceso);
                asignado = true;
                break;
            }
        }
        // Por las dudas, si pasa algo raro lo mandamos a la máxima prioridad
        if (!asignado) {
            t_cola_multinivel* cola_default = list_get(colas_multinivel, 0);
            list_add(cola_default->procesos_ready, proceso);
        }
    } else {
        // Lógica original (FIFO/RR puro)
        list_add(cola_ready, proceso);
    }
}

void* timer_quantum(void* arg) {
    t_args_timer* args = (t_args_timer*) arg;
    t_proceso* proceso_en_exec = args->proceso;
    t_cpu_scheduler* cpu = args->cpu;
    int racha_esperada = args->racha;
    int quantum_ms = config_get_int_value(config_scheduler, "RR_QUANTUM");
    

    usleep(quantum_ms * 1000); 
    

    pthread_mutex_lock(&mutex_exec);
    int pos = buscar_posicion(cola_exec, proceso_en_exec->pid);
    if(pos != -1 && proceso_en_exec->racha_ejecucion == racha_esperada) {
        log_info(logger_scheduler, "Enviando interrupción por fin de quantum al proceso %d", proceso_en_exec->pid);
        enviar_datos(cpu->socket_interrupt, &proceso_en_exec->pid, sizeof(int));
    }
    pthread_mutex_unlock(&mutex_exec);

    free(args);
    return NULL;
}

bool hay_procesos_en_ready() {
    if (strcmp(algoritmo_global, "CMN") == 0) {
        for (int i = 0; i < list_size(colas_multinivel); i++) {
            t_cola_multinivel* cola = list_get(colas_multinivel, i);
            if (!list_is_empty(cola->procesos_ready)) {
                return true;
            }
        }
        return false;
    } else {
        return !list_is_empty(cola_ready);
    }
}

void* planificador_corto_plazo(void* arg) {

    while (1) {
        pthread_mutex_lock(&mutex_ready);


        while(!hay_procesos_en_ready() || !hay_cpu_libre() || compactacion_en_curso){
            pthread_cond_wait(&cond_corto_plazo, &mutex_ready);
        }

        char* algoritmo_a_usar = NULL;
        t_proceso* proceso = sacar_proceso_por_algoritmo(cola_ready, &algoritmo_a_usar);
        pthread_mutex_unlock(&mutex_ready);

        if(proceso == NULL) continue;

         pthread_mutex_lock(&mutex_cpus);
        t_cpu_scheduler* cpu = buscar_cpu_libre();
        if (cpu == NULL) {
            // se la ganaron de mano, devolvemos el proceso a ready
            pthread_mutex_unlock(&mutex_cpus);
            pthread_mutex_lock(&mutex_ready);
            devolver_a_ready(proceso);
            pthread_mutex_unlock(&mutex_ready);
            continue;
        }
         cpu->estado = CPU_OCUPADA;
        pthread_mutex_unlock(&mutex_cpus);

        
            pthread_mutex_lock(&mutex_exec);
            proceso->racha_ejecucion++; 
            int racha_actual = proceso->racha_ejecucion;
            cambiar_estado(proceso, EXEC, logger_scheduler);
            list_add(cola_exec, proceso);
            
            if(cpu->socket != -1) {
                enviar_datos(cpu->socket, &proceso->pid, sizeof(int));
                log_info(logger_scheduler, "PID %d enviado a CPU", proceso->pid);
            } else {
                log_warning(logger_scheduler, "No hay CPU conectada para enviar PID %d", proceso->pid);
            }
            
            pthread_mutex_unlock(&mutex_exec);

            log_info(logger_scheduler, "PID %d enviado a CPU. Algoritmo asignado a su cola: [%s]", proceso->pid, algoritmo_a_usar);

           if(algoritmo_a_usar != NULL && strcmp(algoritmo_a_usar, "RR") == 0) {
                t_args_timer* args_timer = malloc(sizeof(t_args_timer));
                args_timer->proceso = proceso;
                args_timer->cpu = cpu;
                args_timer->racha = racha_actual;
                pthread_t hilo_timer;
                pthread_create(&hilo_timer, NULL, timer_quantum, args_timer);
                pthread_detach(hilo_timer);
            }
        
    }
    return NULL;
}

t_proceso *sacar_proceso_por_algoritmo(t_list* lista, char** algoritmo_ejecucion) {
    if (strcmp(algoritmo_global, "FIFO") == 0 || strcmp(algoritmo_global, "RR") == 0) {
        *algoritmo_ejecucion = algoritmo_global;
        return list_remove(lista, 0); // saca el primer proceso

    } else if (strcmp(algoritmo_global, "CMN") == 0) {
        for (int i = 0; i < list_size(colas_multinivel); i++) {
            t_cola_multinivel* cola_actual = list_get(colas_multinivel, i);
            
            if (!list_is_empty(cola_actual->procesos_ready)) {

                // le aviso al corto plazo qué algoritmo usa esta cola en particular
                *algoritmo_ejecucion = cola_actual->algoritmo; 
                return list_remove(cola_actual->procesos_ready, 0);
            }
        }
    }
    return NULL; 
}
