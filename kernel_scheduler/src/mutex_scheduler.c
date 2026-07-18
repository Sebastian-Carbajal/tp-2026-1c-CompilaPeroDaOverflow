#include "scheduler_main.h"
#include "mutex_scheduler.h"
#include <stdlib.h>
#include <string.h>
#include "planificadores/planificador_mediano_plazo.h"

int preemption_pid_victima = -1;
int preemption_pid_causante = -1;
int preemption_prio_causante = -1;

// [FIX] Con 2+ CPUs dos procesos podian tomar el mismo mutex a la vez.
// Orden: diccionario -> ready -> exec -> preemption
pthread_mutex_t mutex_diccionario_mutex = PTHREAD_MUTEX_INITIALIZER;

void mutex_create(char* nombre){
    t_mutex* mutex_nuevo = malloc(sizeof(t_mutex));
    mutex_nuevo->nombre = strdup(nombre);
    mutex_nuevo->pid_tomador = -1; //EN -1 SIGNIFICA LIBRE
    mutex_nuevo->cola_espera = list_create();

    pthread_mutex_lock(&mutex_diccionario_mutex);
    dictionary_put(diccionario_mutex, nombre, mutex_nuevo);
    pthread_mutex_unlock(&mutex_diccionario_mutex);
}

void mutex_lock(char* nombre, t_proceso* proceso){
    pthread_mutex_lock(&mutex_diccionario_mutex);

    t_mutex* mutex = dictionary_get(diccionario_mutex, nombre);
    if(mutex == NULL) goto fin;

    if(mutex->pid_tomador == -1){
        // mutex libre
        mutex->pid_tomador = proceso->pid;
        log_info(logger_scheduler, "## (%d) Toma el Mutex %s", proceso->pid, nombre);
        cambiar_estado(proceso, READY, logger_scheduler);
        agregar_a_cola_ready(proceso);
        goto fin;
    }

    // mutex ocupado
    cambiar_estado(proceso, BLOCK, logger_scheduler);
    list_add(mutex->cola_espera, proceso);
    lanzar_timer_suspension(proceso->pid, proceso->id_bloqueo);

    // Si el algoritmo es CMN, se corta
    if (strcmp(algoritmo_global, "CMN") != 0) goto fin;

    // Lógica de herencia de prioridades (Solo para CMN)
    t_proceso* tomador = buscar_proceso_en_sistema(mutex->pid_tomador);

    // El tomador no existe, ya tiene una prioridad mejor o igual, se corta.
    if(tomador == NULL || proceso->prioridad >= tomador->prioridad) goto fin;

    int prioridad_anterior = tomador->prioridad;
    tomador->prioridad = proceso->prioridad;
    log_info(logger_scheduler, "## (%d) Cambio de prioridad: %d - %d",
             tomador->pid, prioridad_anterior, tomador->prioridad);

    if (tomador->estadoProceso != READY) {
        goto fin;
    }

    // Si está en READY, se mueve de lista
    // [FIX] Solo lo agregamos a destino si lo sacamos de origen. Si el corto plazo se lo
    // llevo a EXEC en el medio, quedaba en exec Y en ready -> se ejecutaba y terminaba 2 veces
    pthread_mutex_lock(&mutex_ready);
    t_cola_multinivel* cola_origen = list_get(colas_multinivel, prioridad_anterior);
    int pos = buscar_posicion(cola_origen->procesos_ready, tomador->pid);
    if (pos != -1) {
        list_remove(cola_origen->procesos_ready, pos);
        t_cola_multinivel* cola_destino = list_get(colas_multinivel, tomador->prioridad);
        list_add(cola_destino->procesos_ready, tomador);
    }
    pthread_mutex_unlock(&mutex_ready);

fin:
    pthread_mutex_unlock(&mutex_diccionario_mutex);
}

void mutex_unlock(char* nombre, t_proceso* proceso) {
    pthread_mutex_lock(&mutex_diccionario_mutex);

    t_mutex* mutex = dictionary_get(diccionario_mutex, nombre);
    if(mutex == NULL) {
        pthread_mutex_unlock(&mutex_diccionario_mutex);
        return;
    }

    if (mutex->pid_tomador != proceso->pid) {
        log_warning(logger_scheduler, "El proceso %d intentó liberar el Mutex %s pero no es el dueño.", proceso->pid, nombre);
        pthread_mutex_unlock(&mutex_diccionario_mutex);
        return;
    }

    // 1. Libera el Mutex
    mutex->pid_tomador = -1;
    log_info(logger_scheduler, "## (%d) Libera el Mutex %s", proceso->pid, nombre);

    // 2. RESTAURACIÓN DE PRIORIDAD
    if (strcmp(algoritmo_global, "CMN") == 0) {
        if (proceso->prioridad != proceso->prioridad_original) {
            int prio_anterior = proceso->prioridad;
            proceso->prioridad = proceso->prioridad_original;
            log_info(logger_scheduler, "## (%d) Cambio de prioridad: %d - %d",
                     proceso->pid, prio_anterior, proceso->prioridad);
        }
    }

    // 3. Despierta al siguiente
    if(!list_is_empty(mutex->cola_espera)){
        t_proceso* proceso_desbloqueado = list_remove(mutex->cola_espera, 0);
        mutex->pid_tomador = proceso_desbloqueado->pid;
        log_info(logger_scheduler, "## (%d) Toma el Mutex %s", proceso_desbloqueado->pid, nombre);
        
        cambiar_estado(proceso_desbloqueado, READY, logger_scheduler);
        agregar_a_cola_ready(proceso_desbloqueado);
    }

    // 4. El proceso actual vuelve a READY
    cambiar_estado(proceso, READY, logger_scheduler);
    agregar_a_cola_ready(proceso);

    pthread_mutex_unlock(&mutex_diccionario_mutex);
}

// [FIX] Si un proceso terminaba con un mutex tomado, nadie lo liberaba nunca y los que
// esperaban quedaban bloqueados para siempre. Llamar antes del free() del proceso
void liberar_mutexes_de_proceso(int pid) {
    pthread_mutex_lock(&mutex_diccionario_mutex);

    t_list* nombres = dictionary_keys(diccionario_mutex);

    for (int i = 0; i < list_size(nombres); i++) {
        char* nombre = list_get(nombres, i);
        t_mutex* mutex = dictionary_get(diccionario_mutex, nombre);
        if (mutex == NULL) continue;

        // Lo sacamos de la cola de espera si figuraba (sino queda un puntero colgado)
        int pos = buscar_posicion(mutex->cola_espera, pid);
        if (pos != -1) {
            list_remove(mutex->cola_espera, pos);
        }

        if (mutex->pid_tomador != pid) continue;

        mutex->pid_tomador = -1;
        log_info(logger_scheduler, "## (%d) Libera el Mutex %s", pid, nombre);

        if (!list_is_empty(mutex->cola_espera)) {
            t_proceso* siguiente = list_remove(mutex->cola_espera, 0);
            mutex->pid_tomador = siguiente->pid;
            log_info(logger_scheduler, "## (%d) Toma el Mutex %s", siguiente->pid, nombre);
            cambiar_estado(siguiente, READY, logger_scheduler);
            agregar_a_cola_ready(siguiente);
        }
    }

    list_destroy(nombres);
    pthread_mutex_unlock(&mutex_diccionario_mutex);
}

t_proceso* buscar_proceso_en_sistema(int pid) {
    t_proceso* encontrado = NULL;

    // 1. Buscar en EXEC
    encontrado = buscar_por_pid_en_lista(cola_exec, pid);
    if (encontrado != NULL) return encontrado;

    // 2. Buscar en BLOCK
    encontrado = buscar_por_pid_en_lista(cola_block, pid);
    if (encontrado != NULL) return encontrado;

    // 3. Buscar en READY
    if (strcmp(algoritmo_global, "CMN") == 0) {
        // Recorremos las colas multinivel y le pasamos la lista interna de cada una para buscar el proceso por pid
        for(int i = 0; i < list_size(colas_multinivel); i++) {
            t_cola_multinivel* cola = list_get(colas_multinivel, i);
            encontrado = buscar_por_pid_en_lista(cola->procesos_ready, pid);
            if (encontrado != NULL) return encontrado;
        }
    } else {
        // Cola Ready global (FIFO / RR)
        encontrado = buscar_por_pid_en_lista(cola_ready, pid);
        if (encontrado != NULL) return encontrado;
    }

    // Si llegamos hasta acá, el proceso no existe (o ya hizo EXIT)
    return NULL;
}

t_proceso* buscar_por_pid_en_lista(t_list* lista, int pid) {
    if (lista == NULL) return NULL;
    
    for(int i = 0; i < list_size(lista); i++) {
        t_proceso* proceso_en_lista = list_get(lista, i);
        if(proceso_en_lista->pid == pid) {
            return proceso_en_lista;
        }
    }
    return NULL;
}

void agregar_a_cola_ready(t_proceso* proceso) {
    pthread_mutex_lock(&mutex_ready);
    
    if (strcmp(algoritmo_global, "CMN") == 0) {
        t_cola_multinivel* cola_dest = list_get(colas_multinivel, proceso->prioridad);
        list_add(cola_dest->procesos_ready, proceso);
    } else {
        list_add(cola_ready, proceso);
    }
    pthread_mutex_unlock(&mutex_ready);
    pthread_cond_signal(&cond_corto_plazo);
    if (strcmp(algoritmo_global, "CMN") == 0 && queue_preemption) {
        pthread_mutex_lock(&mutex_exec);
        if (!list_is_empty(cola_exec)) {
            t_proceso* proceso_en_exec = list_get(cola_exec, 0);
            if (proceso->prioridad < proceso_en_exec->prioridad) {
                
                
                t_cpu_scheduler* cpu = list_get(lista_cpus, 0); 
                if (cpu != NULL && cpu->socket_interrupt != -1) {

                    pthread_mutex_lock(&mutex_preemption);
                    if (preemption_pid_victima != proceso_en_exec->pid) {
                        log_info(logger_scheduler, "PREEMPTION: PID %d (Prio %d) desaloja a PID %d (Prio %d)", 
                                 proceso->pid, proceso->prioridad, proceso_en_exec->pid, proceso_en_exec->prioridad);
                        preemption_pid_victima = proceso_en_exec->pid;
                        preemption_pid_causante = proceso->pid;
                        preemption_prio_causante = proceso->prioridad;
                        
                        enviar_datos(cpu->socket_interrupt, &proceso_en_exec->pid, sizeof(int));
                    } else if (proceso->prioridad < preemption_prio_causante) {
                        preemption_pid_causante = proceso->pid;
                        preemption_prio_causante = proceso->prioridad;
                    }

                    pthread_mutex_unlock(&mutex_preemption);
                }
            }
        }
        pthread_mutex_unlock(&mutex_exec);
    }
        
}
