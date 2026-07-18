#include "conexion_con_io.h"
#include "../planificadores/planificador_corto_plazo.h"
#include "../planificadores/planificador_mediano_plazo.h"
#include "../mutex_scheduler.h"
#include <pthread.h>

void* hilo_wrapper_desuspender(void* arg) {
    intentar_desuspender_procesos();
    return NULL;
}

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

    // [FIX] Si el modulo se conecto tarde puede haber peticiones esperando en su cola
    if (tipo_io == IO_STDIN) {
        pthread_mutex_lock(&mutex_stdin);
        if (!stdin_ocupado && !list_is_empty(cola_stdin)) {
            t_peticion_io* pet = list_get(cola_stdin, 0);
            stdin_ocupado = enviar_peticion_a_io(&(pet->operacion_io));
        }
        pthread_mutex_unlock(&mutex_stdin);
    } else if (tipo_io == IO_STDOUT) {
        pthread_mutex_lock(&mutex_stdout);
        if (!stdout_ocupado && !list_is_empty(cola_stdout)) {
            t_peticion_io* pet = list_get(cola_stdout, 0);
            stdout_ocupado = enviar_peticion_a_io(&(pet->operacion_io));
        }
        pthread_mutex_unlock(&mutex_stdout);
    } else if (tipo_io == IO_SLEEP) {
        pthread_mutex_lock(&mutex_sleep);
        if (!sleep_ocupado && !list_is_empty(cola_sleep)) {
            t_peticion_io* pet = list_get(cola_sleep, 0);
            sleep_ocupado = enviar_peticion_a_io(&(pet->operacion_io));
        }
        pthread_mutex_unlock(&mutex_sleep);
    }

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
            int size; 
            void* b = recibir_buffer(&size, socket_io); 
            int pid_terminado;
            memcpy(&pid_terminado, b, sizeof(int));
            free(b);

            t_proceso* proceso = NULL;

            // El modulo IO nos tiene que mandar el PID para poder sacar ESE proceso dle block
            //antes sacaba el primero
            pthread_mutex_lock(&mutex_block);
            for(int i = 0; i < list_size(cola_block); i++) {
                t_proceso* p = list_get(cola_block, i);
                if(p->pid == pid_terminado) {
                    proceso = list_remove(cola_block, i);
                    break;
                }
            }
            pthread_mutex_unlock(&mutex_block);

            if (proceso != NULL) {
                // Terminó IO estando en BLOCK -> READY
                log_info(logger_scheduler, "## (%d) finalizó IO y pasa a READY / SUSP. READY", proceso->pid);
                proceso->io_toca_memoria = 0;
                cambiar_estado(proceso, READY, logger_scheduler);
                agregar_a_cola_ready(proceso);
                pthread_cond_signal(&cond_corto_plazo);
            } else {
                // No estaba en BLOCK: estaba suspendido (SUSP.BLOCK) -> SUSP.READY
                t_proceso* susp = NULL;
                pthread_mutex_lock(&mutex_susp_block);
                for(int i = 0; i < list_size(cola_susp_block); i++) {
                    t_proceso* p = list_get(cola_susp_block, i);
                    if(p->pid == pid_terminado) {
                        susp = list_remove(cola_susp_block, i);
                        break;
                    }
                }
                pthread_mutex_unlock(&mutex_susp_block);
                if (susp != NULL) {
                    log_info(logger_scheduler, "## (%d) finalizó IO y pasa a READY / SUSP. READY", susp->pid);
                    cambiar_estado(susp, SUSP_READY, logger_scheduler);
                    pthread_mutex_lock(&mutex_susp_ready);
                    list_add(cola_susp_ready, susp);
                    pthread_mutex_unlock(&mutex_susp_ready);
                    // El proceso terminó su IO estando suspendido: su memoria ya se
                    // liberó al suspenderlo, así que intentamos des-suspenderlo ya.
                    pthread_t hilo_desuspension;
                    pthread_create(&hilo_desuspension, NULL, hilo_wrapper_desuspender, NULL);
                    pthread_detach(hilo_desuspension);
                }
            }
            if (tipo_io == IO_STDIN) {
                pthread_mutex_lock(&mutex_stdin);
                if (!list_is_empty(cola_stdin)) {
                    t_peticion_io* pet_terminada = list_remove(cola_stdin, 0);
                    free(pet_terminada); // NO MÁS MEMORY LEAKS
                }
                if (!list_is_empty(cola_stdin)) {
                    t_peticion_io* pet_siguiente = list_get(cola_stdin, 0);
                    stdin_ocupado = enviar_peticion_a_io(&(pet_siguiente->operacion_io));
                } else {
                    stdin_ocupado = false;
                }
                pthread_mutex_unlock(&mutex_stdin);
            }
            else if (tipo_io == IO_STDOUT) {
                pthread_mutex_lock(&mutex_stdout);
                if (!list_is_empty(cola_stdout)) {
                    t_peticion_io* pet_terminada = list_remove(cola_stdout, 0);
                    free(pet_terminada);
                }
                if (!list_is_empty(cola_stdout)) {
                    t_peticion_io* pet_siguiente = list_get(cola_stdout, 0);
                    stdout_ocupado = enviar_peticion_a_io(&(pet_siguiente->operacion_io));
                } else {
                    stdout_ocupado = false;
                }
                pthread_mutex_unlock(&mutex_stdout);
            } 
            else if (tipo_io == IO_SLEEP) {
                pthread_mutex_lock(&mutex_sleep);
                if (!list_is_empty(cola_sleep)) {
                    t_peticion_io* pet_terminada = list_remove(cola_sleep, 0);
                    free(pet_terminada);
                }
                if (!list_is_empty(cola_sleep)) {
                    t_peticion_io* pet_siguiente = list_get(cola_sleep, 0);
                    sleep_ocupado = enviar_peticion_a_io(&(pet_siguiente->operacion_io));
                } else {
                    sleep_ocupado = false;
                }
                pthread_mutex_unlock(&mutex_sleep);
            }
        }
        else if (operacion == PETICION_LECTURA_A_MEMORIA) {
            int size;
            void* buffer = recibir_buffer(&size, socket_io);

            pthread_mutex_lock(&mutex_peticiones_memoria);
            
            t_paquete* paquete = crear_paquete(PETICION_LECTURA_A_MEMORIA);
            agregar_a_paquete(paquete, buffer, size);
            enviar_paquete(paquete, socket_memoria_global);
            eliminar_paquete(paquete);

            t_op_code op_mem = recibir_operacion(socket_memoria_global);
            if (op_mem == RESPUESTA_TEXTO_MEMORIA) {
                int size_resp;
                void* buf_resp = recibir_buffer(&size_resp, socket_memoria_global);
                // Reenviamos a IO
                t_paquete* paq_resp = crear_paquete(RESPUESTA_TEXTO_MEMORIA);
                agregar_a_paquete(paq_resp, buf_resp, size_resp);
                enviar_paquete(paq_resp, socket_io);
                eliminar_paquete(paq_resp);
                free(buf_resp);
            } else {
                int size_basura; 
                void* basura = recibir_buffer(&size_basura, socket_memoria_global); 
                free(basura);
                enviar_respuesta_ok_paquete(socket_io, op_mem);
            }
            pthread_mutex_unlock(&mutex_peticiones_memoria);
            free(buffer);
        }
        else if (operacion == PETICION_ESCRITURA_A_MEMORIA) {
            int size;
            void* buffer = recibir_buffer(&size, socket_io);

            pthread_mutex_lock(&mutex_peticiones_memoria);
            
            // Reenviamos a memoria
            t_paquete* paquete = crear_paquete(PETICION_ESCRITURA_A_MEMORIA);
            agregar_a_paquete(paquete, buffer, size);
            enviar_paquete(paquete, socket_memoria_global);
            eliminar_paquete(paquete);

            // Esperamos el OK de memoria y se lo reenviamos a IO
            t_op_code op_mem = recibir_operacion(socket_memoria_global);
            int size_basura; 
            void* basura = recibir_buffer(&size_basura, socket_memoria_global); 
            free(basura);
            enviar_respuesta_ok_paquete(socket_io, op_mem);
            
            pthread_mutex_unlock(&mutex_peticiones_memoria);
            free(buffer);
        }
    }
    return NULL;
}
