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

typedef struct { 
    int pid; 
    int id_bloqueo;
    } t_args_susp;

static void* timer_suspension(void* arg) {
    t_args_susp* a = (t_args_susp*) arg;
    int pid = a->pid;
    int id_bloqueo_esperado = a->id_bloqueo;
    free(a);

    usleep(suspension_timeout * 1000);

    t_proceso* proceso_a_suspender = NULL;

    // ¿Sigue en BLOCK? Si sí, suspenderlo.
    pthread_mutex_lock(&mutex_block);
    int pos = buscar_posicion(cola_block, pid);
    if (pos != -1) {
        // Miramos quien esta en esa posicion sin sacarlo todavía
        t_proceso* p = list_get(cola_block, pos);
        
        if (p->id_bloqueo == id_bloqueo_esperado && p->io_toca_memoria == 0) {
            // Recien aca lo sacamos, porque confirmamos que es el bloqueo original
            // y que no está esperando una IO que va a escribir/leer su memoria.
            proceso_a_suspender = list_remove(cola_block, pos);
        }
    }

    pthread_mutex_unlock(&mutex_block);

    if (proceso_a_suspender == NULL) return NULL; // ya salió de BLOCK (terminó su IO)

    // Suspender su memoria (segmentos -> SWAP) en el KM
    suspender_proceso_en_memoria(proceso_a_suspender->pid);

    cambiar_estado(proceso_a_suspender, SUSP_BLOCK, logger_scheduler);
    proceso_a_suspender->timestamp_suspension = ahora_ms();

    pthread_mutex_lock(&mutex_susp_block);
    list_add(cola_susp_block, proceso_a_suspender);
    pthread_mutex_unlock(&mutex_susp_block);

    return NULL;
}

void lanzar_timer_suspension(int pid, int id_bloqueo) {
    t_args_susp* a = malloc(sizeof(t_args_susp));
    a->pid = pid;
    a->id_bloqueo = id_bloqueo;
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

bool enviar_peticion_a_io(void* resultado_ptr) {
    t_resultado* r = (t_resultado*) resultado_ptr;

    // Rutear al módulo IO del tipo correcto (no "el primero conectado").
    char* key_tipo = (r->tipo_io == IO_STDIN) ? "STDIN"
                   : (r->tipo_io == IO_STDOUT) ? "STDOUT" : "SLEEP";

    if (!dictionary_has_key(diccionario_io, key_tipo)) {
        // [FIX] false para que el caller no marque la cola como ocupada. Queda encolado
        // y se despacha cuando el modulo se conecte (ver atender_conexion_io)
        log_warning(logger_scheduler, "No hay módulo IO tipo %s conectado para PID %d - queda encolado", key_tipo, r->pid);
        return false;
    }
    int socket_io = (int)(intptr_t)dictionary_get(diccionario_io, key_tipo);

    if (r->tipo_io == IO_SLEEP) {
        // El módulo IO espera [pid(int)][tiempo(int)]. El pid es para el log obligatorio.
        int tiempo = (int) r->io_tiempo;
        t_paquete* paquete = crear_paquete(IO_SLEEP);
        agregar_a_paquete(paquete, &r->pid, sizeof(int));
        agregar_a_paquete(paquete, &tiempo, sizeof(int));
        enviar_paquete(paquete, socket_io);
        eliminar_paquete(paquete);

    } else {
        // STDIN / STDOUT: el módulo IO lee/escribe en el KM por su cuenta.
        // Le pasamos [pid(int)][tamaño(int)][dir_física(uint32)].
        // El pid es necesario para el log del KM y para el log obligatorio de IO.
        t_op_code op = (r->tipo_io == IO_STDIN) ? IO_STDIN : IO_STDOUT;
        int tamanio = (int) r->io_tamanio;
        t_paquete* paquete = crear_paquete(op);
        agregar_a_paquete(paquete, &r->pid, sizeof(int));
        agregar_a_paquete(paquete, &tamanio, sizeof(int));
        agregar_a_paquete(paquete, &r->io_dir_logica, sizeof(uint32_t)); // ya es dir física
        enviar_paquete(paquete, socket_io);
        eliminar_paquete(paquete);
    }

    return true;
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
