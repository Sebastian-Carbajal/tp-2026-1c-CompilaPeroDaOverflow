#ifndef MUTEX_SCHEDULER_H
#define MUTEX_SCHEDULER_H

#include <commons/collections/dictionary.h>
#include <commons/collections/list.h>
#include <utils/proceso.h>
#include <utils/utils.h>
#include "./conexiones_scheduler/conexion_con_cpu.h"

typedef struct {
    char* nombre;
    int pid_tomador;
    t_list* cola_espera;
} t_mutex;

extern pthread_mutex_t mutex_preemption;
extern int preemption_pid_victima;
extern int preemption_pid_causante;
extern int preemption_prio_causante;

extern pthread_mutex_t mutex_diccionario_mutex; // protege el diccionario y las structs t_mutex

void mutex_create(char* nombre);
void mutex_lock(char* nombre, t_proceso* proceso);
void mutex_unlock(char* nombre, t_proceso* proceso);

void liberar_mutexes_de_proceso(int pid); // Libera los mutex que tenga tomados y lo saca de las colas de espera

t_proceso* buscar_proceso_en_sistema(int pid); // Busca por pid de proceso en todas las colas y devuelve un puntero al proceso o NULL 
t_proceso* buscar_por_pid_en_lista(t_list* lista, int pid); // Busca por pid de proceso en una lista dada

void agregar_a_cola_ready(t_proceso* proceso); // Agrega un proceso a la cola de ready correspondiente según el algoritmo

#endif