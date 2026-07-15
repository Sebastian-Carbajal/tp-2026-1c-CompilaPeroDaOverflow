#ifndef KERNEL_SCHEDULER_H
#define KERNEL_SCHEDULER_H

#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <stdbool.h>
#include <pthread.h>
#include <utils/utils.h>
#include <utils/proceso.h>
#include <stdint.h>
#include <commons/log.h>
#include <commons/config.h>
#include <commons/collections/dictionary.h>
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
extern int socket_memoria_notif;         // 2da conexión al KM (notificaciones)
extern pthread_mutex_t mutex_peticiones_memoria;  // serializa request-response al KM

extern t_list* cola_susp_ready;
extern t_list* cola_susp_block;
extern pthread_mutex_t mutex_susp_ready;
extern pthread_mutex_t mutex_susp_block;

extern int suspension_timeout;
extern bool queue_preemption;

extern t_dictionary* diccionario_mutex;
extern t_dictionary* diccionario_io;

// Compactación: mientras está activa, el corto plazo no envía procesos.
extern volatile bool compactacion_en_curso;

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

typedef struct {
    t_proceso* proceso;
    t_resultado operacion_io; 
} t_peticion_io;

extern t_list* cola_stdin;
extern t_list* cola_stdout;
extern t_list* cola_sleep;

extern bool stdin_ocupado;
extern bool stdout_ocupado;
extern bool sleep_ocupado;

extern pthread_mutex_t mutex_stdin;
extern pthread_mutex_t mutex_stdout;
extern pthread_mutex_t mutex_sleep;
#endif