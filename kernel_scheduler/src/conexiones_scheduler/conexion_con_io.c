#include "conexion_con_io.h"
#include "../planificadores/planificador_corto_plazo.h"
#include "../mutex_scheduler.h"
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
            // Consumir el buffer del paquete de fin
            int size; 
            void* b = recibir_buffer(&size, socket_io); 
            if (b == NULL) {
            log_error(logger_scheduler, "Error: Se recibio un buffer NULL. La I/O se desconecto.");
            break; 
            }

            //Se necesita que el modulo IO maneje PIDS 
            int pid;
            memcpy(&pid, b, sizeof(int));
            free(b);

            pthread_mutex_lock(&mutex_block);
            int pos = buscar_posicion(cola_block, pid);
            t_proceso* proceso = NULL;
            if (pos != -1) {
            proceso = list_remove(cola_block, pos);
            }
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
                int pos_susp = buscar_posicion(cola_susp_block, pid);
                t_proceso* susp = NULL;
                if(pos_susp != -1){
                susp = list_remove(cola_susp_block, pos_susp);
                }
                pthread_mutex_unlock(&mutex_susp_block);
                if (susp != NULL) {
                    log_info(logger_scheduler, "## (%d) finalizó IO y pasa a READY / SUSP. READY", susp->pid);
                    cambiar_estado(susp, SUSP_READY, logger_scheduler);
                    pthread_mutex_lock(&mutex_susp_ready);
                    list_add(cola_susp_ready, susp);
                    pthread_mutex_unlock(&mutex_susp_ready);
                    // El chequeo de memoria esta incluido en la funcion de intnetar desuspender
                    //SI no hay memoria, no se va a desuspender

                    intentar_desuspender_procesos();
                }
            }
        }
    }
    return NULL;
}
