#include "conexion_con_cpu.h"
#include "../scheduler_main.h"
#include <utils/proceso.h>
#include "../planificadores/planificador_corto_plazo.h"
#include "../planificadores/planificador_largo_plazo.h"
#include "../mutex_scheduler.h"
#include <pthread.h>
#include <string.h>

t_resultado recibir_resultado_cpu(int socket) {
    t_resultado resultado;
    memset(&resultado, 0, sizeof(t_resultado));
    int op;
    if(recibir_datos(socket, &op, sizeof(int)) == -1) {
        resultado.motivo = -1; // Marca de desconexión
        return resultado;
    }
    resultado.motivo = (t_motivo_resultado_cpu)op;
    return resultado;
}


//SE ENCARGARIA DE LAS SYSCALLS Y FIN DE QUANTUM DE UN PROCESO
void* atender_conexion_cpu(void* arg) {

    int socket_cliente = *(int*)arg;
    free(arg);

    log_info(logger_scheduler, "Hilo iniciado para atender a la CPU en el socket %d", socket_cliente);

    while (1) {

        // HAY QUE CREAR T_RESULTADO Y RECIBIR_RESULTADO_CPU 
        // Suponiendo que recibir_resultado_cpu ya des-serializa todo:
        // Por ahora, asumimos que se recibe correctamente.
        t_resultado resultado = recibir_resultado_cpu(socket_cliente);

        // Si la CPU se desconectó, salir del loop
        if(resultado.motivo == (t_motivo_resultado_cpu)-1) {
            log_info(logger_scheduler, "CPU desconectada del socket %d", socket_cliente);
            break;
        }

        if(resultado.motivo != FIN_QUANTUM) {
            log_info(logger_scheduler, "## (%d) - Solicitó syscall: %s", resultado.pid, motivo_a_string(resultado.motivo));
        } else {
            // El log de fin de quantum lo hacemos dentro del case
        }

        // Buscamos el proceso
        pthread_mutex_lock(&mutex_exec);
        int pos = buscar_posicion(cola_exec, resultado.pid);
        t_proceso* proceso = NULL;
        if(pos != -1){
            proceso = list_remove(cola_exec, pos);
        }
        pthread_mutex_unlock(&mutex_exec);

        if(proceso == NULL && resultado.motivo != INIT_PROC) {
            log_error(logger_scheduler, "Proceso %d no encontrado en EXEC", resultado.pid);
            continue;
        }

        switch (resultado.motivo) {
            case INIT_PROC: { 
                t_proceso* proc_nuevo = crear_proceso(resultado.path, resultado.prioridad, logger_scheduler);
                pthread_mutex_lock(&mutex_new);
                list_add(cola_new, proc_nuevo);
                pthread_mutex_unlock(&mutex_new);

                pthread_cond_signal(&cond_largo_plazo); // despierta largo plazo
                break;
            }

            case FIN_QUANTUM: { 
                log_info(logger_scheduler, "## (%d) - Desalojado por fin de quantum", proceso->pid);

                cambiar_estado(proceso, READY, logger_scheduler);

                pthread_mutex_lock(&mutex_ready);
                list_add(cola_ready, proceso);
                pthread_mutex_unlock(&mutex_ready);

                pthread_cond_signal(&cond_corto_plazo);
                break;
            }

            case MUTEX_CREATE:{
                // En este TP, los syscalls traen un `path` o campo string auxiliar. Lo usaremos como el nombre del mutex.
                mutex_create(resultado.path);
                
                // Devuelve a EXEC o READY según convención
                cambiar_estado(proceso, READY, logger_scheduler);
                pthread_mutex_lock(&mutex_ready);
                list_add(cola_ready, proceso);
                pthread_mutex_unlock(&mutex_ready);
                pthread_cond_signal(&cond_corto_plazo);
                break;
            }

            case MUTEX_LOCK: {
                mutex_lock(resultado.path, proceso);
                break;
            }

            case MUTEX_UNLOCK: {
                mutex_unlock(resultado.path, proceso);
                break;
            }

            case IO_SOLICITADA: {
                // ACA SERIA CUANDO UN PROCESO SOLICITA IO
                // El proceso pasa a BLOCK
                cambiar_estado(proceso, BLOCK, logger_scheduler);
                
                pthread_mutex_lock(&mutex_block);
                list_add(cola_block, proceso);
                pthread_mutex_unlock(&mutex_block);
                
                // Buscar socket de IO genérico o específico y mandar mensaje.
                // Como "IO_SOLICITADA" abarca SLEEP, STDIN, STDOUT, necesitamos enviar el paquete correspondiente a I/O.
                // Vamos a suponer que agarramos la primera interfaz IO que esté conectada en el diccionario
                t_list* keys = dictionary_keys(diccionario_io);
                if(!list_is_empty(keys)) {
                    int socket_io = (int)(intptr_t)dictionary_get(diccionario_io, list_get(keys, 0));
                    
                    // Acá se debería crear el paquete según el tipo de IO y mandarlo.
                    // Ejemplo para SLEEP: t_paquete* p = crear_paquete(IO_SLEEP);
                    // agregar_a_paquete(p, &tiempo, sizeof(int));
                    // enviar_paquete(p, socket_io);
                    // Por simplicidad, se omite la serialización exacta acá.
                }
                list_destroy(keys);
                break;
            }

            case EXIT: { 
                log_info(logger_scheduler, "## (%d) finalizó su ejecución con motivo de EXIT", proceso->pid);
                cambiar_estado(proceso, ESTADO_EXIT, logger_scheduler);
                // Liberar memoria del proceso o llamar a finalizacion
                break; 
            }
            default:
                break;
        }
    }
    return NULL;
}

char* motivo_a_string(t_motivo_resultado_cpu motivo) {
    switch(motivo) {
        case INIT_PROC: return "INIT_PROC";
        case FIN_QUANTUM: return "FIN_QUANTUM";
        case IO_SOLICITADA: return "IO_SOLICITADA";
        case EXIT: return "EXIT";
        case SEG_FAULT: return "SEG_FAULT";
        case MUTEX_CREATE: return "MUTEX_CREATE";
        case MUTEX_LOCK: return "MUTEX_LOCK";
        case MUTEX_UNLOCK: return "MUTEX_UNLOCK";
        case MEM_ALLOC: return "MEM_ALLOC";
        case MEM_FREE: return "MEM_FREE";
        default: return "DESCONOCIDO";
    }
}
