#include "mutex_scheduler.h"
#include "scheduler_main.h"
#include <stdlib.h>
#include <string.h>


void mutex_create(char* nombre){
    t_mutex* mutex_nuevo = malloc(sizeof(t_mutex));
    mutex_nuevo->nombre = strdup(nombre);
    mutex_nuevo->pid_tomador = -1; //EN -1 SIGNIFICA LIBRE
    mutex_nuevo->cola_espera = list_create();
    
    dictionary_put(diccionario_mutex, nombre, mutex_nuevo);
}

void mutex_lock(char* nombre, t_proceso* proceso){
    t_mutex* mutex = dictionary_get(diccionario_mutex, nombre);
    if(mutex == NULL) return; 

    if(mutex->pid_tomador == -1){
        // mutex libre
        mutex->pid_tomador = proceso->pid;
        log_info(logger_scheduler, "## (%d) Toma el Mutex %s", proceso->pid, nombre);
        cambiar_estado(proceso, READY, logger_scheduler);
        pthread_mutex_lock(&mutex_ready);
        list_add(cola_ready, proceso);
        pthread_mutex_unlock(&mutex_ready);
        pthread_cond_signal(&cond_corto_plazo);
    } else {
        // mutex ocupado
        cambiar_estado(proceso, BLOCK, logger_scheduler);
        list_add(mutex->cola_espera, proceso);
    }
}

void mutex_unlock(char* nombre, t_proceso* proceso){
    t_mutex* mutex = dictionary_get(diccionario_mutex, nombre);
    if(mutex == NULL) return;

    if(mutex->pid_tomador == proceso->pid){
        mutex->pid_tomador = -1;
        log_info(logger_scheduler, "## (%d) Libera el Mutex %s", proceso->pid, nombre);

        if(!list_is_empty(mutex->cola_espera)){
            t_proceso* proceso_desbloqueado = list_remove(mutex->cola_espera, 0);
            mutex->pid_tomador = proceso_desbloqueado->pid;
            log_info(logger_scheduler, "## (%d) Toma el Mutex %s", proceso_desbloqueado->pid, nombre);
            
            cambiar_estado(proceso_desbloqueado, READY, logger_scheduler);
            pthread_mutex_lock(&mutex_ready);
            list_add(cola_ready, proceso_desbloqueado);
            pthread_mutex_unlock(&mutex_ready);
            pthread_cond_signal(&cond_corto_plazo);
        }
        

        cambiar_estado(proceso, READY, logger_scheduler);
        pthread_mutex_lock(&mutex_ready);
        list_add(cola_ready, proceso);
        pthread_mutex_unlock(&mutex_ready);
        pthread_cond_signal(&cond_corto_plazo);
    }
}
