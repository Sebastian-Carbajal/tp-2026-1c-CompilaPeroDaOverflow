#ifndef KERNEL_SCHEDULER_H
#define KERNEL_SCHEDULER_H

#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <utils/utils.h>
#include <stdint.h>
#include <commons/log.h>
#include <commons/config.h>
#include <utils/utils.h>
#include <utils/conexion.h>

void* atender_conexion_cpu(void* arg);

t_list *cola_new   = NULL;
t_list *cola_ready = NULL;
t_list *cola_exec   = NULL;

extern pthread_mutex_t mutex_new;
extern pthread_mutex_t mutex_ready;
extern pthread_mutex_t mutex_exec;
extern pthread_cond_t  cond_largo_plazo;
extern pthread_cond_t  cond_corto_plazo;

extern t_log* logger_scheduler;
extern t_config* config_scheduler;

#endif