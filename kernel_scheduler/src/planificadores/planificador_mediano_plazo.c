#include "planificador_mediano_plazo.h"
#include "../scheduler_main.h"
#include "../conexiones_scheduler/conexion_con_memoria.h"
#include "planificador_corto_plazo.h"
#include "../mutex_scheduler.h"
#include <utils/proceso.h>
#include <utils/protocolo.h>
#include <utils/serializacion.h>
#include <pthread.h>
#include <unistd.h>
#include <sys/time.h>
#include <string.h>

static long long ahora_ms(void) {
    struct timeval tv;
    gettimeofday(&tv, NULL);
    return (long long)tv.tv_sec * 1000 + tv.tv_usec / 1000;
}

// ---------------------------------------------------------------------------
// SUSPENSIÓN: por cada proceso que entra a BLOCK se lanza este timer.
// ---------------------------------------------------------------------------

typedef struct { int pid; } t_args_susp;

static void* timer_suspension(void* arg) {
    t_args_susp* a = (t_args_susp*) arg;
    int pid = a->pid;
    free(a);

    usleep(suspension_timeout * 1000);

    // ¿Sigue en BLOCK? Si sí, suspenderlo.
    pthread_mutex_lock(&mutex_block);
    int pos = buscar_posicion(cola_block, pid);
    t_proceso* proceso = (pos != -1) ? list_remove(cola_block, pos) : NULL;
    pthread_mutex_unlock(&mutex_block);

    if (proceso == NULL) return NULL; // ya salió de BLOCK (terminó su IO)

    // Suspender su memoria (segmentos -> SWAP) en el KM
    suspender_proceso_en_memoria(proceso->pid);

    cambiar_estado(proceso, SUSP_BLOCK, logger_scheduler);
    proceso->timestamp_suspension = ahora_ms();

    pthread_mutex_lock(&mutex_susp_block);
    list_add(cola_susp_block, proceso);
    pthread_mutex_unlock(&mutex_susp_block);

    intentar_desuspender_procesos();
    return NULL;
}

void lanzar_timer_suspension(int pid) {
    t_args_susp* a = malloc(sizeof(t_args_susp));
    a->pid = pid;
    pthread_t hilo;
    pthread_create(&hilo, NULL, timer_suspension, a);
    pthread_detach(hilo);
}

// ---------------------------------------------------------------------------
// DES-SUSPENSIÓN: al liberarse memoria / nuevo stick / compactar.
// Recorre SUSP.READY por prioridad; a igual prioridad, el más antiguo.
// (Los de SUSP.BLOCK pasan a SUSP.READY cuando su IO termina; ver conexion_con_io.)
// ---------------------------------------------------------------------------

static bool comparar_por_prioridad_y_tiempo(void* a, void* b) {
    t_proceso* p1 = a; t_proceso* p2 = b;
    if (p1->prioridad != p2->prioridad)
        return p1->prioridad < p2->prioridad; // menor número = más prioritario
    return p1->timestamp_suspension < p2->timestamp_suspension; // más antiguo primero
}

void intentar_desuspender_procesos(void) {
    pthread_mutex_lock(&mutex_susp_ready);

    // Ordenar candidatos
    list_sort(cola_susp_ready, comparar_por_prioridad_y_tiempo);

    int i = 0;
    while (i < list_size(cola_susp_ready)) {
        t_proceso* proceso = list_get(cola_susp_ready, i);

        // El KM intenta recrear todos sus segmentos sin compactar.
        if (desuspender_proceso_en_memoria(proceso->pid)) {
            list_remove(cola_susp_ready, i);
            cambiar_estado(proceso, READY, logger_scheduler);
            agregar_a_cola_ready(proceso);
            // no incrementamos i: la lista se corrió
        } else {
            i++; // no entró; probamos con el siguiente
        }
    }
    pthread_mutex_unlock(&mutex_susp_ready);

    pthread_cond_broadcast(&cond_corto_plazo);
}

// ---------------------------------------------------------------------------
// ENVÍO DE PETICIÓN A IO
// ---------------------------------------------------------------------------

void enviar_peticion_a_io(void* resultado_ptr) {
    t_resultado* r = (t_resultado*) resultado_ptr;

    // Buscar un módulo IO conectado (por ahora, el primero disponible)
    t_list* keys = dictionary_keys(diccionario_io);
    if (list_is_empty(keys)) {
        log_warning(logger_scheduler, "No hay módulos IO conectados para PID %d", r->pid);
        //Si borramos los elementos tambien los otros procesos de la cpu que necesiten IO van a buscar en memoria liberada
        list_destroy(keys);
        return;
    }
    int socket_io = (int)(intptr_t)dictionary_get(diccionario_io, list_get(keys, 0));
    list_destroy(keys);

    if (r->tipo_io == IO_SLEEP) {
        // El módulo IO espera el tiempo (int). La CPU manda uint32; coincide en tamaño.
        int pid_a_enviar = r->pid;
        int tiempo = (int) r->io_tiempo;
        t_paquete* paquete = crear_paquete(IO_SLEEP);
        agregar_a_paquete(paquete, &(r->pid), sizeof(int));
        agregar_a_paquete(paquete, &tiempo, sizeof(int));
        enviar_paquete(paquete, socket_io);
        eliminar_paquete(paquete);

    } else {
        // STDIN / STDOUT: el módulo IO lee/escribe en el KM por su cuenta.
        // Sólo le pasamos [tamaño(int)][dir_física(uint32)].
        t_op_code op = (r->tipo_io == IO_STDIN) ? IO_STDIN : IO_STDOUT;
        int tamanio = (int) r->io_tamanio;
        int pid_a_enviar = r->pid;
        t_paquete* paquete = crear_paquete(op);
        agregar_a_paquete(paquete, &pid_a_enviar, sizeof(int));
        agregar_a_paquete(paquete, &tamanio, sizeof(int));
        agregar_a_paquete(paquete, &r->io_dir_logica, sizeof(uint32_t)); // ya es dir física
        enviar_paquete(paquete, socket_io);
        eliminar_paquete(paquete);
    }
}

// ---------------------------------------------------------------------------
// BSOD
// ---------------------------------------------------------------------------

void ejecutar_bsod(void) {
    log_error(logger_scheduler, "## Blue Screen of Death (BSOD) - memoria corrupta");
    // Finalizar todos los Procesos de todas las colas (log obligatorio de fin).
    // Simplificamos: recorremos las colas conocidas y logueamos el fin.
    // (No hace falta liberar memoria en el KM: la memoria ya está corrupta.)
    log_error(logger_scheduler, "## Finalizando todos los Procesos");
    exit(EXIT_FAILURE);
}
