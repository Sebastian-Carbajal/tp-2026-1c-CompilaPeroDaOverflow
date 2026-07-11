#include "conexion_con_io.h"
#include "../planificadores/planificador_corto_plazo.h"
#include "../planificadores/planificador_mediano_plazo.h"
#include "../mutex_scheduler.h"
#include <pthread.h>

void* atender_conexion_io(void* arg) {
    int socket_io = *(int*)arg;
    free(arg);

    // El módulo IO nos informa su tipo (IO_SLEEP/IO_STDIN/IO_STDOUT) para rutear por tipo.
    int tipo_io;
    recibir_datos(socket_io, &tipo_io, sizeof(int));
    char* key = (tipo_io == IO_STDIN) ? "STDIN"
              : (tipo_io == IO_STDOUT) ? "STDOUT" : "SLEEP";

    log_info(logger_scheduler, "Hilo iniciado para atender módulo I/O tipo %s en socket %d", key, socket_io);
    dictionary_put(diccionario_io, key, (void*)(intptr_t)socket_io);

    while (1) {
        t_op_code operacion = recibir_operacion(socket_io);

        if (operacion == (t_op_code)-1) {
            log_info(logger_scheduler, "Módulo I/O tipo %s desconectado (socket %d)", key, socket_io);
            dictionary_remove(diccionario_io, key);
            close(socket_io);
            break;
        }

        if (operacion == IO_FIN_OPERACION) {
            // Consumir el buffer del paquete de fin
            int size; void* b = recibir_buffer(&size, socket_io); free(b);

            // El fin de IO nos dice qué PID terminó. Como el módulo IO original
            // no manda el PID, tomamos el primero de BLOCK (modelo 1-a-1 de IO).
            // Si el proceso estaba suspendido, está en SUSP.BLOCK.
            pthread_mutex_lock(&mutex_block);
            t_proceso* proceso = list_is_empty(cola_block) ? NULL : list_remove(cola_block, 0);
            pthread_mutex_unlock(&mutex_block);

            if (proceso != NULL) {
                // Terminó IO estando en BLOCK -> READY
                log_info(logger_scheduler, "## (%d) finalizó IO y pasa a READY / SUSP. READY", proceso->pid);
                cambiar_estado(proceso, READY, logger_scheduler);
                agregar_a_cola_ready(proceso);
                pthread_cond_signal(&cond_corto_plazo);
            } else {
                // No estaba en BLOCK: estaba suspendido (SUSP.BLOCK) -> SUSP.READY
                pthread_mutex_lock(&mutex_susp_block);
                t_proceso* susp = list_is_empty(cola_susp_block) ? NULL : list_remove(cola_susp_block, 0);
                pthread_mutex_unlock(&mutex_susp_block);
                if (susp != NULL) {
                    log_info(logger_scheduler, "## (%d) finalizó IO y pasa a READY / SUSP. READY", susp->pid);
                    cambiar_estado(susp, SUSP_READY, logger_scheduler);
                    pthread_mutex_lock(&mutex_susp_ready);
                    list_add(cola_susp_ready, susp);
                    pthread_mutex_unlock(&mutex_susp_ready);
                    // El proceso terminó su IO estando suspendido: su memoria ya se
                    // liberó al suspenderlo, así que intentamos des-suspenderlo ya.
                    intentar_desuspender_procesos();
                }
            }
        }
    }
    return NULL;
}
