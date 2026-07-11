#include "conexion_con_memoria.h"
#include "../scheduler_main.h"
#include "../planificadores/planificador_mediano_plazo.h"
#include <utils/protocolo.h>
#include <utils/serializacion.h>
#include <utils/conexion.h>
#include <pthread.h>
#include <string.h>

// ============================================================================
// PETICIONES REQUEST-RESPONSE (socket_memoria_global)
// Todas serializadas con mutex_peticiones_memoria para no cruzar respuestas.
// ============================================================================

void finalizar_proceso_en_memoria(int pid) {
    pthread_mutex_lock(&mutex_peticiones_memoria);
    t_paquete* paquete = crear_paquete(FINALIZAR_PROCESO);
    agregar_a_paquete(paquete, &pid, sizeof(int));
    enviar_paquete(paquete, socket_memoria_global);
    eliminar_paquete(paquete);
    // Consumir la respuesta OK del KM
    recibir_operacion(socket_memoria_global);
    int size; void* b = recibir_buffer(&size, socket_memoria_global); free(b);
    pthread_mutex_unlock(&mutex_peticiones_memoria);
}

bool crear_segmento_en_memoria(int pid, int id_segmento, uint32_t tamanio) {
    pthread_mutex_lock(&mutex_peticiones_memoria);
    t_paquete* paquete = crear_paquete(CREAR_SEGMENTO);
    agregar_a_paquete(paquete, &pid, sizeof(int));
    agregar_a_paquete(paquete, &id_segmento, sizeof(int));
    agregar_a_paquete(paquete, &tamanio, sizeof(uint32_t));
    enviar_paquete(paquete, socket_memoria_global);
    eliminar_paquete(paquete);

    t_op_code resp = recibir_operacion(socket_memoria_global);
    int size; void* b = recibir_buffer(&size, socket_memoria_global); free(b);
    pthread_mutex_unlock(&mutex_peticiones_memoria);

    return (resp == RESPUESTA_OK);
}

void eliminar_segmento_en_memoria(int pid, int id_segmento) {
    pthread_mutex_lock(&mutex_peticiones_memoria);
    t_paquete* paquete = crear_paquete(ELIMINAR_SEGMENTO);
    agregar_a_paquete(paquete, &pid, sizeof(int));
    agregar_a_paquete(paquete, &id_segmento, sizeof(int));
    enviar_paquete(paquete, socket_memoria_global);
    eliminar_paquete(paquete);

    recibir_operacion(socket_memoria_global);
    int size; void* b = recibir_buffer(&size, socket_memoria_global); free(b);
    pthread_mutex_unlock(&mutex_peticiones_memoria);
}

bool suspender_proceso_en_memoria(int pid) {
    pthread_mutex_lock(&mutex_peticiones_memoria);
    t_paquete* paquete = crear_paquete(SUSPENDER_PROCESO);
    agregar_a_paquete(paquete, &pid, sizeof(int));
    enviar_paquete(paquete, socket_memoria_global);
    eliminar_paquete(paquete);

    t_op_code resp = recibir_operacion(socket_memoria_global);
    int size; void* b = recibir_buffer(&size, socket_memoria_global); free(b);
    pthread_mutex_unlock(&mutex_peticiones_memoria);
    return (resp == RESPUESTA_OK);
}

bool desuspender_proceso_en_memoria(int pid) {
    pthread_mutex_lock(&mutex_peticiones_memoria);
    t_paquete* paquete = crear_paquete(DESUSPENDER_PROCESO);
    agregar_a_paquete(paquete, &pid, sizeof(int));
    enviar_paquete(paquete, socket_memoria_global);
    eliminar_paquete(paquete);

    t_op_code resp = recibir_operacion(socket_memoria_global);
    int size; void* b = recibir_buffer(&size, socket_memoria_global); free(b);
    pthread_mutex_unlock(&mutex_peticiones_memoria);
    return (resp == RESPUESTA_OK_DESUSPENSION);
}

void* leer_datos_de_memoria(int pid, uint32_t dir_fisica, uint32_t tamanio) {
    pthread_mutex_lock(&mutex_peticiones_memoria);
    t_paquete* paquete = crear_paquete(PETICION_LECTURA_A_MEMORIA);
    agregar_a_paquete(paquete, &pid, sizeof(int));
    agregar_a_paquete(paquete, &dir_fisica, sizeof(uint32_t));
    agregar_a_paquete(paquete, &tamanio, sizeof(uint32_t));
    enviar_paquete(paquete, socket_memoria_global);
    eliminar_paquete(paquete);

    t_op_code resp = recibir_operacion(socket_memoria_global);
    int size;
    void* buffer = recibir_buffer(&size, socket_memoria_global);
    pthread_mutex_unlock(&mutex_peticiones_memoria);

    if (resp != RESPUESTA_TEXTO_MEMORIA) { free(buffer); return NULL; }
    return buffer; // el llamador libera
}

void escribir_datos_en_memoria(int pid, uint32_t dir_fisica, void* datos, uint32_t tamanio) {
    pthread_mutex_lock(&mutex_peticiones_memoria);
    t_paquete* paquete = crear_paquete(PETICION_ESCRITURA_A_MEMORIA);
    agregar_a_paquete(paquete, &pid, sizeof(int));
    agregar_a_paquete(paquete, &dir_fisica, sizeof(uint32_t));
    agregar_a_paquete(paquete, &tamanio, sizeof(uint32_t));
    agregar_a_paquete(paquete, datos, tamanio);
    enviar_paquete(paquete, socket_memoria_global);
    eliminar_paquete(paquete);

    recibir_operacion(socket_memoria_global);
    int size; void* b = recibir_buffer(&size, socket_memoria_global); free(b);
    pthread_mutex_unlock(&mutex_peticiones_memoria);
}

// ============================================================================
// SEGUNDA CONEXIÓN: mensajes que INICIA el Kernel Memory
// ============================================================================

int conectar_notificaciones_memoria(char* ip, char* puerto) {
    int socket = crear_conexion(ip, puerto, logger_scheduler);
    if (socket != -1) {
        enviar_handshake(socket, HANDSHAKE_NOTIFICACIONES);
    }
    return socket;
}

extern void desalojar_todas_las_cpus(void); // definida en cpu_scheduler / conexion_con_cpu

void* atender_notificaciones_memoria(void* arg) {
    int socket = *(int*)arg;
    free(arg);

    while (1) {
        t_op_code operacion = recibir_operacion(socket);
        if (operacion == (t_op_code)-1) {
            log_warning(logger_scheduler, "Conexión de notificaciones con Memoria cerrada");
            break;
        }
        // Consumir el buffer (estos mensajes vienen como paquetes vacíos)
        int size; void* b = recibir_buffer(&size, socket); free(b);

        switch (operacion) {
            case RESPUESTA_NECESITA_COMPACTACION: {
                log_info(logger_scheduler, "## Inicio de compactación");
                compactacion_en_curso = true;
                // Desalojar todas las CPUs y confirmar al KM
                desalojar_todas_las_cpus();
                enviar_respuesta_ok_paquete(socket, DESALOJO_CONFIRMADO);
                break;
            }
            case COMPACTACION_FINALIZADA: {
                log_info(logger_scheduler, "## Fin de compactación");
                compactacion_en_curso = false;
                // Tras compactar se liberó/reordenó memoria: intentar des-suspender.
                intentar_desuspender_procesos();
                // Replanificar: despertar al corto plazo
                pthread_cond_broadcast(&cond_corto_plazo);
                break;
            }
            case NOTIFICAR_NUEVA_MEMORIA: {
                log_info(logger_scheduler, "## Memoria disponible ampliada - intentando des-suspender");
                intentar_desuspender_procesos();
                break;
            }
            case NOTIFICAR_MEMORIA_CORRUPTA: {
                log_error(logger_scheduler, "## Memoria corrupta detectada");
                ejecutar_bsod();
                break;
            }
            default:
                log_warning(logger_scheduler, "Notificación desconocida de Memoria: %d", operacion);
                break;
        }
    }
    return NULL;
}
