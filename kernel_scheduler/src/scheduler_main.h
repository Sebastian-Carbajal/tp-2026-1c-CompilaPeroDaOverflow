#ifndef KERNEL_SCHEDULER_H
#define KERNEL_SCHEDULER_H

#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <utils/utils.h>
#include <stdint.h>
#include <commons/log.h>
#include <commons/config.h>
#include <commons/collections/dictionary.h>
#include <utils/utils.h>
#include <utils/conexion.h>

void* atender_conexion_cpu(void* arg);

extern t_list *cola_new;
extern t_list *cola_ready;
extern t_list *cola_exec;
extern t_list *cola_block;

extern pthread_mutex_t mutex_new;
extern pthread_mutex_t mutex_ready;
extern pthread_mutex_t mutex_exec;
extern pthread_mutex_t mutex_block;
extern pthread_cond_t  cond_largo_plazo;
extern pthread_cond_t  cond_corto_plazo;

extern char* algoritmo_global;

extern t_log* logger_scheduler;
extern t_config* config_scheduler;

extern int socket_cpu_global;
extern int socket_memoria_global;

extern t_dictionary* diccionario_mutex;
extern t_dictionary* diccionario_io;

typedef struct {
    int nivel_prioridad;
    char* algoritmo;
    t_list* procesos_ready;
    pthread_mutex_t mutex_cola;
} t_cola_multinivel;

extern t_list* colas_multinivel;
extern char* algoritmo_global;

extern t_list* lista_cpus;
extern pthread_mutex_t mutex_cpus;
void inicializar_planificadores(void);

#endif