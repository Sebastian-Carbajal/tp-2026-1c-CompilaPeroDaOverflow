#include "conexion_con_io.h"
#include "../planificadores/planificador_corto_plazo.h"
#include <pthread.h>

void* atender_conexion_io(void* arg) {
    int socket_io = *(int*)arg;
    free(arg);

    log_info(logger_scheduler, "Hilo iniciado para atender módulo I/O en socket %d", socket_io);
    char key[10];
    sprintf(key, "%d", socket_io);
    dictionary_put(diccionario_io, key, (void*)(intptr_t)socket_io);

    while (1) {
        t_op_code operacion = recibir_operacion(socket_io);

        if (operacion == (t_op_code)-1) {
            log_info(logger_scheduler, "Módulo I/O desconectado (socket %d)", socket_io);
            dictionary_remove(diccionario_io, key);
            close(socket_io);
            break;
        }

        if (operacion == IO_FIN_OPERACION) {
            pthread_mutex_lock(&mutex_block);
            if (!list_is_empty(cola_block)) {
                t_proceso* proceso = list_remove(cola_block, 0);
                pthread_mutex_unlock(&mutex_block);

                log_info(logger_scheduler, "## (%d) finalizó IO y pasa a READY / SUSP. READY", proceso->pid);
                
                cambiar_estado(proceso, READY, logger_scheduler);
                
                pthread_mutex_lock(&mutex_ready);
                list_add(cola_ready, proceso);
                pthread_mutex_unlock(&mutex_ready);
                
                pthread_cond_signal(&cond_corto_plazo);
            } else {
                pthread_mutex_unlock(&mutex_block);
            }
        }
    }
    return NULL;
}
