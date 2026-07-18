#include "conexion_con_cpu.h"
#include "../scheduler_main.h"
#include <utils/proceso.h>
#include "../planificadores/planificador_corto_plazo.h"
#include "../planificadores/planificador_largo_plazo.h"
#include "../planificadores/planificador_mediano_plazo.h"
#include "../planificadores/cpu_scheduler.h"
#include "conexion_con_memoria.h"
#include "../mutex_scheduler.h"
#include <pthread.h>
#include <string.h>


t_proceso* sacar_de_exec(int pid) {
    pthread_mutex_lock(&mutex_exec);
    int pos = buscar_posicion(cola_exec, pid);
    t_proceso* proceso = (pos != -1) ? list_remove(cola_exec, pos) : NULL;
    pthread_mutex_unlock(&mutex_exec);
    if (proceso == NULL) {
        log_error(logger_scheduler, "Proceso %d no encontrado en EXEC", pid);
    }
    return proceso;
}

t_resultado recibir_resultado_cpu(int socket) {
    t_resultado resultado;
    memset(&resultado, 0, sizeof(t_resultado));
    int op;
    if(recibir_datos(socket, &op, sizeof(int)) == -1) {
        resultado.motivo = -1; // Marca de desconexión
        return resultado;
    }
    resultado.motivo = (t_motivo_resultado_cpu)op;
    recibir_datos(socket, &resultado.pid, sizeof(int));
    recibir_datos(socket, &resultado.id_cpu, sizeof(int));

    switch (resultado.motivo) {
        case INIT_PROC: {
            recibir_datos(socket, &resultado.prioridad, sizeof(int));
            int size_path;
            recibir_datos(socket, &size_path, sizeof(int));
            resultado.path = malloc(size_path);
            recibir_datos(socket, resultado.path, size_path);
            break;
        }
        case IO_SOLICITADA: {
            recibir_datos(socket, &resultado.tipo_io, sizeof(int));
            if (resultado.tipo_io == IO_SLEEP) {
                recibir_datos(socket, &resultado.io_tiempo, sizeof(uint32_t));
            } else { // STDIN / STDOUT
                recibir_datos(socket, &resultado.io_dir_logica, sizeof(uint32_t));
                recibir_datos(socket, &resultado.io_tamanio, sizeof(uint32_t));
            }
            break;
        }
        case MEM_ALLOC: {
            recibir_datos(socket, &resultado.id_segmento, sizeof(int));
            recibir_datos(socket, &resultado.tam_segmento, sizeof(uint32_t));
            break;
        }
        case MEM_FREE: {
            recibir_datos(socket, &resultado.id_segmento, sizeof(int));
            break;
        }
        case MUTEX_CREATE:
        case MUTEX_LOCK:
        case MUTEX_UNLOCK: {
            int len;
            recibir_datos(socket, &len, sizeof(int));
            resultado.nombre_mutex = malloc(len);
            recibir_datos(socket, resultado.nombre_mutex, len);
            break;
        }
        default:
            break;
    }

    return resultado;
}


//SE ENCARGARIA DE LAS SYSCALLS Y FIN DE QUANTUM DE UN PROCESO
void* atender_conexion_cpu(void* arg) {

    int socket_cliente = *(int*)arg;
    free(arg);

    log_info(logger_scheduler, "Hilo iniciado para atender a la CPU en el socket %d", socket_cliente);

    while (1) {

        t_resultado resultado = recibir_resultado_cpu(socket_cliente);

        if(resultado.motivo == (t_motivo_resultado_cpu)-1) {
            log_info(logger_scheduler, "CPU desconectada del socket %d", socket_cliente);
            break;
        }

        if(resultado.motivo != FIN_QUANTUM) {
            log_info(logger_scheduler, "## (%d) - Solicitó syscall: %s", resultado.pid, motivo_a_string(resultado.motivo));
        }

        // [FIX] Bug B: NO sacar de EXEC acá. Cada case saca el proceso de EXEC
        // cuando lo necesita (vía sacar_de_exec). Si lo sacábamos acá también,
        // el segundo sacar_de_exec devolvía NULL y rompía fin de quantum/IO/exit.
        // El único que NO está en EXEC es INIT_PROC (lo pide el proceso en EXEC,
        // pero crea uno nuevo), así que ese case no llama a sacar_de_exec.

        switch (resultado.motivo) {
            case INIT_PROC: { 
                t_proceso* proc_nuevo = crear_proceso(resultado.path, resultado.prioridad, logger_scheduler);
                pthread_mutex_lock(&mutex_new);
                list_add(cola_new, proc_nuevo);
                pthread_mutex_unlock(&mutex_new);

                pthread_cond_signal(&cond_largo_plazo); // despierta largo plazo
                int respuesta_cpu = CONTINUAR_EJECUCION_CPU;
                enviar_datos(socket_cliente, &respuesta_cpu, sizeof(int));
                break;
            }

            case FIN_QUANTUM: { 
                t_proceso* proceso = sacar_de_exec(resultado.pid);
                if (proceso == NULL) break;

                if (proceso->pid == preemption_pid_victima) {
        log_info(logger_scheduler, "## (%d) Prioridad: %d - Desalojado por cola más prioritaria por el proceso %d con prioridad %d", 
                 proceso->pid,                   
                 proceso->prioridad,             
                 preemption_pid_causante,        
                 preemption_prio_causante);      
        
                 preemption_pid_victima = -1; 
                } else {
        log_info(logger_scheduler, "## (%d) - Desalojado por fin de quantum", proceso->pid);
                }

                cambiar_estado(proceso, READY, logger_scheduler);

                agregar_a_cola_ready(proceso);

                liberar_cpu(resultado.id_cpu);
                break;
            }

            case MUTEX_CREATE:{
                t_proceso* proceso = sacar_de_exec(resultado.pid);
                if (proceso == NULL) break;
                mutex_create(resultado.nombre_mutex);
                cambiar_estado(proceso, READY, logger_scheduler);
                agregar_a_cola_ready(proceso);
                liberar_cpu(resultado.id_cpu);
                break;
            }

            case MUTEX_LOCK: {
                t_proceso* proceso = sacar_de_exec(resultado.pid);
                if (proceso == NULL) break;
                mutex_lock(resultado.nombre_mutex, proceso);
                liberar_cpu(resultado.id_cpu);
                break;
            }

            case MUTEX_UNLOCK: {
                t_proceso* proceso = sacar_de_exec(resultado.pid);
                if (proceso == NULL) break;
                mutex_unlock(resultado.nombre_mutex, proceso);
                liberar_cpu(resultado.id_cpu);
                break;
            }

            case MEM_ALLOC: {
                t_proceso* proceso = sacar_de_exec(resultado.pid);
                if (proceso == NULL) break;
                // El scheduler oficia de intermediario: pide al KM crear el segmento.
                bool ok = crear_segmento_en_memoria(resultado.pid, resultado.id_segmento, resultado.tam_segmento);
                if (!ok) {
                    // El KM devolvió SEG_FAULT (sin espacio): finalizamos el Proceso.
                    log_info(logger_scheduler, "## (%d) finalizó su ejecución con motivo de SEG_FAULT", proceso->pid);
                    cambiar_estado(proceso, ESTADO_EXIT, logger_scheduler);
                    finalizar_proceso_en_memoria(proceso->pid);
                    liberar_cpu(resultado.id_cpu);
                    break;
                }
                cambiar_estado(proceso, READY, logger_scheduler);
                agregar_a_cola_ready(proceso);
                liberar_cpu(resultado.id_cpu);
                break;
            }

            case MEM_FREE: {
                t_proceso* proceso = sacar_de_exec(resultado.pid);
                if (proceso == NULL) break;
                eliminar_segmento_en_memoria(resultado.pid, resultado.id_segmento);
                cambiar_estado(proceso, READY, logger_scheduler);
                agregar_a_cola_ready(proceso);
                liberar_cpu(resultado.id_cpu);
                break;
            }

            case IO_SOLICITADA: {
                t_proceso* proceso = sacar_de_exec(resultado.pid);
                if (proceso == NULL) break;

                cambiar_estado(proceso, BLOCK, logger_scheduler);

                proceso->id_bloqueo++;

                // Si la IO va a tocar memoria (STDIN/STDOUT), no debe suspenderse
                // mientras está en vuelo: el dato llegaría a un segmento ya swappeado.
                proceso->io_toca_memoria =
                    (resultado.tipo_io == IO_STDIN || resultado.tipo_io == IO_STDOUT) ? 1 : 0;

                pthread_mutex_lock(&mutex_block);
                list_add(cola_block, proceso);
                pthread_mutex_unlock(&mutex_block);
                liberar_cpu(resultado.id_cpu);

                // Timer de suspensión: si sigue en BLOCK tras SUSPENSION_TIMEOUT,
                // el mediano plazo lo suspende.
                lanzar_timer_suspension(proceso->pid, proceso->id_bloqueo);

                t_peticion_io* peticion = malloc(sizeof(t_peticion_io));
                peticion->proceso = proceso;
                peticion->operacion_io = resultado; 

                // [FIX] El flag ocupado se setea con lo que devuelve el envio, no antes.
                // Si la IO no estaba conectada se marcaba ocupado igual y la cola quedaba trabada
                if (resultado.tipo_io == IO_STDIN) {
                    pthread_mutex_lock(&mutex_stdin);
                    list_add(cola_stdin, peticion);
                    if (!stdin_ocupado) {
                        t_peticion_io* pet_a_enviar = list_get(cola_stdin, 0);
                        stdin_ocupado = enviar_peticion_a_io(&(pet_a_enviar->operacion_io));
                    }
                    pthread_mutex_unlock(&mutex_stdin);
                }
                else if (resultado.tipo_io == IO_STDOUT) {
                    pthread_mutex_lock(&mutex_stdout);
                    list_add(cola_stdout, peticion);
                    if (!stdout_ocupado) {
                        t_peticion_io* pet_a_enviar = list_get(cola_stdout, 0);
                        stdout_ocupado = enviar_peticion_a_io(&(pet_a_enviar->operacion_io));
                    }
                    pthread_mutex_unlock(&mutex_stdout);
                }
                else if (resultado.tipo_io == IO_SLEEP) {
                    pthread_mutex_lock(&mutex_sleep);
                    list_add(cola_sleep, peticion);
                    if (!sleep_ocupado) {
                        t_peticion_io* pet_a_enviar = list_get(cola_sleep, 0);
                        sleep_ocupado = enviar_peticion_a_io(&(pet_a_enviar->operacion_io));
                    }
                    pthread_mutex_unlock(&mutex_sleep);
                }
                break;
            }

            case SEG_FAULT: {
                t_proceso* proceso = sacar_de_exec(resultado.pid);
                if (proceso == NULL) break;
                log_info(logger_scheduler, "## (%d) finalizó su ejecución con motivo de SEG_FAULT", proceso->pid);
                cambiar_estado(proceso, ESTADO_EXIT, logger_scheduler);
                finalizar_proceso_en_memoria(proceso->pid);
                liberar_cpu(resultado.id_cpu);
                liberar_mutexes_de_proceso(proceso->pid);
                intentar_desuspender_procesos();

                if (proceso->path != NULL) {
                    free(proceso->path);
                }
                free(proceso);

                break;
            }

            case EXIT: { 
                t_proceso* proceso = sacar_de_exec(resultado.pid);
                if (proceso == NULL) break;
                
                log_info(logger_scheduler, "## (%d) finalizó su ejecución con motivo de EXIT", proceso->pid);
                cambiar_estado(proceso, ESTADO_EXIT, logger_scheduler);
                // [FIX] Bug A: avisar al Kernel Memory que libere la memoria del Proceso.
                finalizar_proceso_en_memoria(proceso->pid);
                liberar_cpu(resultado.id_cpu);
                // [FIX] Si terminaba con un mutex tomado, los que esperaban quedaban colgados
                liberar_mutexes_de_proceso(proceso->pid);
                //SI termina un proceso, que otros intenten entrar inmediatamanete
                intentar_desuspender_procesos();

                if (proceso->path != NULL) {
                    free(proceso->path);
                }
                free(proceso);

                break; 
            }
            default:
                break;
        }
        
        if (resultado.path != NULL) {
            free(resultado.path);
        }
        if (resultado.nombre_mutex != NULL) {
            free(resultado.nombre_mutex);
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
