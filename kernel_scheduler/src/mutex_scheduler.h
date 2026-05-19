#ifndef MUTEX_SCHEDULER_H
#define MUTEX_SCHEDULER_H

#include <commons/collections/list.h>
#include <utils/proceso.h>

typedef struct {
    char* nombre;
    int pid_tomador;
    t_list* cola_espera;
} t_mutex;

void mutex_create(char* nombre);
void mutex_lock(char* nombre);
void mutex_unlock(char* nombre);

#endif