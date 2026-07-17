#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <pthread.h>
#include <unistd.h>
#include <signal.h>
#include <commons/log.h>
#include <commons/config.h>
#include <commons/collections/list.h>
#include <commons/collections/dictionary.h>
#include <utils/conexion.h>
#include <utils/protocolo.h>
#include <utils/serializacion.h>
#include "memoria_usuario.h"

typedef struct {
    uint32_t pc;
    uint8_t ax, bx, cx, dx;
    uint32_t eax, ebx, ecx, edx;
    uint32_t si, di;
} t_contexto;

typedef struct {
    int pid;
    t_list* instrucciones;
    t_contexto* contexto;
    t_list* tabla_segmentos;
} t_proceso_memoria;

t_log* logger;
t_config* config;

t_list* lista_procesos;
pthread_mutex_t mutex_procesos;
pthread_mutex_t mutex_memoria;

int socket_scheduler;         // peticiones request-response del scheduler
int socket_scheduler_notif;   // mensajes que inicia el KM (compactación, notificaciones)
int socket_swap;
pthread_mutex_t mutex_scheduler;   // protege el envío por socket_scheduler_notif
pthread_mutex_t mutex_swap;

// Datos del SWAP (informados por el módulo al conectarse)
uint32_t swap_tamanio_total = 0;
uint32_t swap_block_size = 0;
uint32_t swap_cantidad_bloques = 0;

char* scripts_basepath;
int instruction_delay;
int compaction_delay;
uint32_t segment_max_size;

// --- Procesos ---

t_proceso_memoria* buscar_proceso(int pid) {
    pthread_mutex_lock(&mutex_procesos);
    for (int i = 0; i < list_size(lista_procesos); i++) {
        t_proceso_memoria* proc = list_get(lista_procesos, i);
        if (proc->pid == pid) {
            pthread_mutex_unlock(&mutex_procesos);
            return proc;
        }
    }
    pthread_mutex_unlock(&mutex_procesos);
    return NULL;
}

t_list* cargar_instrucciones(char* path_relativo) {
    char path_completo[512];
    snprintf(path_completo, sizeof(path_completo), "%s/%s", scripts_basepath, path_relativo);

    FILE* archivo = fopen(path_completo, "r");
    if (archivo == NULL) {
        log_error(logger, "No se pudo abrir: %s", path_completo);
        return NULL;
    }

    t_list* instrucciones = list_create();
    char linea[256];
    while (fgets(linea, sizeof(linea), archivo) != NULL) {
        size_t len = strlen(linea);
        if (len > 0 && linea[len - 1] == '\n') linea[len - 1] = '\0';
        list_add(instrucciones, strdup(linea));
    }
    fclose(archivo);
    return instrucciones;
}

void km_crear_proceso(int pid, char* path) {
    t_proceso_memoria* nuevo = malloc(sizeof(t_proceso_memoria));
    nuevo->pid = pid;
    nuevo->instrucciones = cargar_instrucciones(path);
    nuevo->contexto = malloc(sizeof(t_contexto));
    memset(nuevo->contexto, 0, sizeof(t_contexto));
    nuevo->tabla_segmentos = list_create();

    pthread_mutex_lock(&mutex_procesos);
    list_add(lista_procesos, nuevo);
    pthread_mutex_unlock(&mutex_procesos);

    log_info(logger, "## PID: %d - Proceso Creado", pid);
}

char* obtener_instruccion(int pid, uint32_t pc) {
    t_proceso_memoria* proc = buscar_proceso(pid);
    if (proc == NULL || proc->instrucciones == NULL) return NULL;
    if (pc >= list_size(proc->instrucciones)) return NULL;
    return list_get(proc->instrucciones, pc);
}

void disparar_bsod(int socket_caido) {
    log_error(logger, "## Blue Screen of Death (BSOD) - Conexión perdida con el hardware en socket %d", socket_caido);
    
    
    pthread_mutex_lock(&mutex_scheduler);
    if (socket_scheduler_notif != -1) {
        enviar_respuesta_ok_paquete(socket_scheduler_notif, NOTIFICAR_MEMORIA_CORRUPTA);
    }
    pthread_mutex_unlock(&mutex_scheduler);
    
    // Le damos una fracción de segundo para asegurar que el paquete 
    // viaje por la red antes de clavar el exit()
    usleep(50000); 
    
    
    exit(EXIT_FAILURE); 
}

// --- Operaciones sobre Memory Sticks ---

// Escribe 'tamanio' bytes desde 'datos' a la direccion fisica global.
// Si cruza el limite de un stick, divide la operacion.
int escribir_en_sticks(uint32_t direccion_fisica, void* datos, uint32_t tamanio) {
    uint32_t escritos = 0;

    while (escritos < tamanio) {
        uint32_t offset_local;
        int socket_stick = stick_de_direccion(direccion_fisica + escritos, &offset_local);
        if (socket_stick == -1) return -1;

        // Cuanto entra en este stick desde offset_local
        t_list* sticks = obtener_memory_sticks();
        uint32_t tam_stick = 0;
        for (int i = 0; i < list_size(sticks); i++) {
            t_memory_stick* s = list_get(sticks, i);
            if (s->socket == socket_stick) { tam_stick = s->tamanio; break; }
        }

        uint32_t espacio_en_stick = tam_stick - offset_local;
        uint32_t a_escribir = tamanio - escritos;
        if (a_escribir > espacio_en_stick) a_escribir = espacio_en_stick;

        t_paquete* paquete = crear_paquete(STICK_ESCRIBIR_BLOQUE);
        agregar_a_paquete(paquete, &offset_local, sizeof(uint32_t));
        agregar_a_paquete(paquete, &a_escribir, sizeof(uint32_t));
        agregar_a_paquete(paquete, (char*)datos + escritos, a_escribir);
        enviar_paquete(paquete, socket_stick);
        eliminar_paquete(paquete);

        t_op_code resp = recibir_operacion(socket_stick);

        if (resp == (t_op_code)-1) {
            disparar_bsod(socket_stick);
        }

        int size_resp;
        void* buffer_resp = recibir_buffer(&size_resp, socket_stick);
        if (buffer_resp != NULL) free(buffer_resp);
        if (resp != RESPUESTA_OK_STICK) return -1;

        escritos += a_escribir;
    }
    return 0;
}

// Lee 'tamanio' bytes desde la direccion fisica global a un buffer nuevo.
void* leer_de_sticks(uint32_t direccion_fisica, uint32_t tamanio) {
    void* resultado = malloc(tamanio);
    uint32_t leidos = 0;

    while (leidos < tamanio) {
        uint32_t offset_local;
        int socket_stick = stick_de_direccion(direccion_fisica + leidos, &offset_local);
        if (socket_stick == -1) { free(resultado); return NULL; }

        t_list* sticks = obtener_memory_sticks();
        uint32_t tam_stick = 0;
        for (int i = 0; i < list_size(sticks); i++) {
            t_memory_stick* s = list_get(sticks, i);
            if (s->socket == socket_stick) { tam_stick = s->tamanio; break; }
        }

        uint32_t espacio_en_stick = tam_stick - offset_local;
        uint32_t a_leer = tamanio - leidos;
        if (a_leer > espacio_en_stick) a_leer = espacio_en_stick;

        t_paquete* paquete = crear_paquete(STICK_LEER_BLOQUE);
        agregar_a_paquete(paquete, &offset_local, sizeof(uint32_t));
        agregar_a_paquete(paquete, &a_leer, sizeof(uint32_t));
        enviar_paquete(paquete, socket_stick);
        eliminar_paquete(paquete);

        t_op_code resp = recibir_operacion(socket_stick);

        if (resp == (t_op_code)-1) {
            free(resultado); 
            disparar_bsod(socket_stick);
        }

        int size;
        void* buffer = recibir_buffer(&size, socket_stick);

        if (resp != RESPUESTA_OK_STICK) { free(resultado); return NULL; }
        memcpy((char*)resultado + leidos, buffer, a_leer);
        free(buffer);

        leidos += a_leer;
    }
    return resultado;
}

// Traduce direccion logica a fisica usando la tabla de segmentos.
// Devuelve -1 si hay segmentation fault.
int traducir_direccion(t_proceso_memoria* proc, uint32_t dir_logica, uint32_t tamanio, uint32_t* dir_fisica) {
    int num_segmento = dir_logica / segment_max_size;
    uint32_t desplazamiento = dir_logica % segment_max_size;

    t_segmento* seg = buscar_segmento(proc->tabla_segmentos, num_segmento);
    if (seg == NULL) return -1;

    if (desplazamiento + tamanio > seg->tamanio) return -1;

    *dir_fisica = seg->base + desplazamiento;
    return 0;
}

// --- Compactación ---

void compactar(int fd_que_pide) {
    log_info(logger, "## Inicio de compactación");

    // Pedir al scheduler que desaloje todas las CPUs (por el canal de notificaciones)
    pthread_mutex_lock(&mutex_scheduler);
    enviar_respuesta_ok_paquete(socket_scheduler_notif, RESPUESTA_NECESITA_COMPACTACION);
    // Esperar confirmacion de desalojo
    t_op_code resp = recibir_operacion(socket_scheduler_notif);
    int size;
    void* buffer = recibir_buffer(&size, socket_scheduler_notif);
    free(buffer);
    pthread_mutex_unlock(&mutex_scheduler);

    if (resp != DESALOJO_CONFIRMADO) {
        log_error(logger, "No se confirmó el desalojo para compactar");
        return;
    }

    // Recolectar todos los segmentos de todos los procesos, ordenarlos por base
    pthread_mutex_lock(&mutex_memoria);
    pthread_mutex_lock(&mutex_procesos);

    t_list* todos_segmentos = list_create();
    for (int i = 0; i < list_size(lista_procesos); i++) {
        t_proceso_memoria* proc = list_get(lista_procesos, i);
        for (int j = 0; j < list_size(proc->tabla_segmentos); j++) {
            list_add(todos_segmentos, list_get(proc->tabla_segmentos, j));
        }
    }

    // Ordenar por base ascendente (bubble simple)
    for (int i = 0; i < list_size(todos_segmentos); i++) {
        for (int j = 0; j < list_size(todos_segmentos) - 1 - i; j++) {
            t_segmento* a = list_get(todos_segmentos, j);
            t_segmento* b = list_get(todos_segmentos, j + 1);
            if (a->base > b->base) {
                list_replace(todos_segmentos, j, b);
                list_replace(todos_segmentos, j + 1, a);
            }
        }
    }

    // [FIX VM] Compactación en DOS FASES para no corromper datos:
    // Fase 1: leer TODO el contenido a buffers en RAM y calcular destinos.
    // Si moviéramos de a uno, un segmento podría pisar a otro aún no leído.
    typedef struct { t_segmento* seg; void* datos; uint32_t base_nueva; } t_mov;
    t_list* movimientos = list_create();
    uint32_t base_destino = 0;
    for (int i = 0; i < list_size(todos_segmentos); i++) {
        t_segmento* seg = list_get(todos_segmentos, i);
        t_mov* m = malloc(sizeof(t_mov));
        m->seg = seg;
        m->base_nueva = base_destino;
        m->datos = (seg->base != base_destino) ? leer_de_sticks(seg->base, seg->tamanio) : NULL;
        list_add(movimientos, m);
        base_destino += seg->tamanio;
    }

    // Fase 2: escribir cada segmento en su nueva posición y actualizar su base.
    for (int i = 0; i < list_size(movimientos); i++) {
        t_mov* m = list_get(movimientos, i);
        if (m->datos != NULL) {
            escribir_en_sticks(m->base_nueva, m->datos, m->seg->tamanio);
            free(m->datos);
        }
        m->seg->base = m->base_nueva;
    }

    // [FIX VM] Reconstruir la lista de huecos: tras compactar hay un único
    // hueco libre desde base_destino hasta el final de la memoria.
    resetear_huecos_desde(base_destino);

    list_destroy_and_destroy_elements(movimientos, free);
    list_destroy(todos_segmentos);
    pthread_mutex_unlock(&mutex_procesos);
    pthread_mutex_unlock(&mutex_memoria);

    usleep(compaction_delay * 1000);
    log_info(logger, "## Fin de compactación");

    // Avisar al scheduler que termino
    pthread_mutex_lock(&mutex_scheduler);
    enviar_respuesta_ok_paquete(socket_scheduler_notif, COMPACTACION_FINALIZADA);
    pthread_mutex_unlock(&mutex_scheduler);
}

// Notifica al Scheduler que se liberó memoria (MEM_FREE / fin de proceso), para
// que el mediano plazo intente des-suspender procesos. Fire-and-forget, mismo
// patrón que la notificación de "stick nuevo". Reusamos NOTIFICAR_NUEVA_MEMORIA
// porque el Scheduler ya la mapea a intentar_desuspender_procesos().
void notificar_memoria_disponible(void) {
    pthread_mutex_lock(&mutex_scheduler);
    if (socket_scheduler_notif != -1) {
        enviar_respuesta_ok_paquete(socket_scheduler_notif, NOTIFICAR_NUEVA_MEMORIA);
    }
    pthread_mutex_unlock(&mutex_scheduler);
}

// --- SWAP: reserva y E/S de bloques (síncrono, protegido por mutex_swap) ---

// Reserva un bloque libre en el SWAP. Devuelve el número de bloque, o -1.
int swap_reservar_bloque(void) {
    if (socket_swap == -1) return -1;
    pthread_mutex_lock(&mutex_swap);

    enviar_respuesta_ok_paquete(socket_swap, SWAP_RESERVAR_BLOQUE);

    t_op_code resp = recibir_operacion(socket_swap);
    if (resp != RESPUESTA_OK_SWAP) { pthread_mutex_unlock(&mutex_swap); return -1; }
    int size;
    void* buffer = recibir_buffer(&size, socket_swap);
    int bloque = -1;
    if (buffer != NULL && size >= (int)sizeof(int)) memcpy(&bloque, buffer, sizeof(int));
    free(buffer);

    pthread_mutex_unlock(&mutex_swap);
    return bloque;
}

// Escribe 'tamanio' bytes de 'datos' en el bloque de SWAP indicado.
// El SWAP siempre trabaja con bloques completos; se rellena con ceros.
int swap_escribir_bloque(int numero_bloque, void* datos, uint32_t tamanio) {
    if (socket_swap == -1) return -1;
    pthread_mutex_lock(&mutex_swap);

    void* bloque_completo = calloc(1, swap_block_size);
    uint32_t a_copiar = (tamanio < swap_block_size) ? tamanio : swap_block_size;
    memcpy(bloque_completo, datos, a_copiar);

    t_paquete* paquete = crear_paquete(SWAP_ESCRIBIR_BLOQUE);
    agregar_a_paquete(paquete, &numero_bloque, sizeof(int));
    agregar_a_paquete(paquete, bloque_completo, swap_block_size);
    enviar_paquete(paquete, socket_swap);
    eliminar_paquete(paquete);
    free(bloque_completo);

    t_op_code resp = recibir_operacion(socket_swap);
    int size;
    void* buffer = recibir_buffer(&size, socket_swap);
    free(buffer);

    pthread_mutex_unlock(&mutex_swap);
    return (resp == RESPUESTA_OK_SWAP) ? 0 : -1;
}

// Lee un bloque completo de SWAP a un buffer nuevo (de swap_block_size bytes).
void* swap_leer_bloque(int numero_bloque) {
    if (socket_swap == -1) return NULL;
    pthread_mutex_lock(&mutex_swap);

    t_paquete* paquete = crear_paquete(SWAP_LEER_BLOQUE);
    agregar_a_paquete(paquete, &numero_bloque, sizeof(int));
    enviar_paquete(paquete, socket_swap);
    eliminar_paquete(paquete);

    t_op_code resp = recibir_operacion(socket_swap);
    if (resp != RESPUESTA_OK_SWAP) { pthread_mutex_unlock(&mutex_swap); return NULL; }
    int size;
    void* buffer = recibir_buffer(&size, socket_swap);

    pthread_mutex_unlock(&mutex_swap);
    return buffer; // el llamador libera
}

// Libera (marca como disponible) un bloque en el SWAP.
int swap_liberar_bloque(int numero_bloque) {
    if (socket_swap == -1) return -1;
    pthread_mutex_lock(&mutex_swap);

    t_paquete* paquete = crear_paquete(SWAP_LIBERAR_BLOQUE);
    agregar_a_paquete(paquete, &numero_bloque, sizeof(int));
    enviar_paquete(paquete, socket_swap);
    eliminar_paquete(paquete);

    t_op_code resp = recibir_operacion(socket_swap);
    int size; void* b = recibir_buffer(&size, socket_swap); free(b);

    pthread_mutex_unlock(&mutex_swap);
    return (resp == RESPUESTA_OK_SWAP) ? 0 : -1;
}

// --- Suspensión / Des-suspensión ---
// Guardamos, por cada segmento suspendido, qué bloques de SWAP ocupa.
// Un bloque nunca mezcla datos de dos segmentos (regla del enunciado).

typedef struct {
    int id_segmento;
    uint32_t tamanio;
    t_list* bloques;   // lista de int* con los números de bloque, en orden
} t_segmento_swappeado;

// tabla_swap: por PID, lista de t_segmento_swappeado
t_dictionary* tabla_swap;
pthread_mutex_t mutex_tabla_swap;

// Mueve todos los segmentos del Proceso a SWAP y libera su memoria principal.
void suspender_proceso(int pid) {
    t_proceso_memoria* proc = buscar_proceso(pid);
    if (proc == NULL) return;

    t_list* segmentos_swap = list_create();

    pthread_mutex_lock(&mutex_memoria);
    // Copiamos la referencia de los segmentos actuales (los vamos a liberar)
    int cant = list_size(proc->tabla_segmentos);
    for (int i = 0; i < cant; i++) {
        t_segmento* seg = list_get(proc->tabla_segmentos, i);

        // Leer el contenido del segmento desde los sticks
        void* datos = leer_de_sticks(seg->base, seg->tamanio);

        // Partir en bloques y reservar/escribir cada uno
        t_segmento_swappeado* ss = malloc(sizeof(t_segmento_swappeado));
        ss->id_segmento = seg->id;
        ss->tamanio = seg->tamanio;
        ss->bloques = list_create();

        uint32_t escritos = 0;
        while (escritos < seg->tamanio) {
            int bloque = swap_reservar_bloque();
            uint32_t resto = seg->tamanio - escritos;
            uint32_t a_escribir = (resto < swap_block_size) ? resto : swap_block_size;
            swap_escribir_bloque(bloque, (char*)datos + escritos, a_escribir);

            int* pb = malloc(sizeof(int));
            *pb = bloque;
            list_add(ss->bloques, pb);
            escritos += a_escribir;
        }
        if (datos != NULL) free(datos);
        list_add(segmentos_swap, ss);
    }

    // Liberar toda la memoria principal del Proceso
    liberar_todos_los_segmentos(proc->tabla_segmentos);
    pthread_mutex_unlock(&mutex_memoria);

    // Registrar en la tabla de swap
    char key[16];
    snprintf(key, sizeof(key), "%d", pid);
    pthread_mutex_lock(&mutex_tabla_swap);
    dictionary_put(tabla_swap, key, segmentos_swap);
    pthread_mutex_unlock(&mutex_tabla_swap);

    log_info(logger, "## PID: %d - Proceso Suspendido (%d segmentos a SWAP)", pid, cant);
}

// Libera en el SWAP todos los bloques de un Proceso y borra su entrada de tabla_swap.
// Segura de llamar aunque el proceso no esté suspendido (no hace nada en ese caso).
void liberar_swap_de_proceso(int pid) {
    char key[16];
    snprintf(key, sizeof(key), "%d", pid);

    pthread_mutex_lock(&mutex_tabla_swap);
    t_list* segmentos_swap = dictionary_remove(tabla_swap, key);
    pthread_mutex_unlock(&mutex_tabla_swap);
    if (segmentos_swap == NULL) return;

    for (int i = 0; i < list_size(segmentos_swap); i++) {
        t_segmento_swappeado* ss = list_get(segmentos_swap, i);
        for (int b = 0; b < list_size(ss->bloques); b++) {
            int* pb = list_get(ss->bloques, b);
            swap_liberar_bloque(*pb);
        }
        list_destroy_and_destroy_elements(ss->bloques, free);
        free(ss);
    }
    list_destroy(segmentos_swap);
}

// Restaura los segmentos del Proceso desde SWAP a memoria principal,
// regenerando su tabla de segmentos. Devuelve 0 si pudo, -1 si no hay espacio.
int desuspender_proceso(int pid) {
    char key[16];
    snprintf(key, sizeof(key), "%d", pid);

    pthread_mutex_lock(&mutex_tabla_swap);
    t_list* segmentos_swap = dictionary_get(tabla_swap, key);
    pthread_mutex_unlock(&mutex_tabla_swap);
    if (segmentos_swap == NULL) return -1;

    t_proceso_memoria* proc = buscar_proceso(pid);
    if (proc == NULL) return -1;

    pthread_mutex_lock(&mutex_memoria);

    // Chequear que entren todos sin compactar (requisito del mediano plazo)
    uint32_t total = 0;
    for (int i = 0; i < list_size(segmentos_swap); i++) {
        t_segmento_swappeado* ss = list_get(segmentos_swap, i);
        total += ss->tamanio;
    }
    if (!hay_espacio_total(total)) { pthread_mutex_unlock(&mutex_memoria); return -1; }

    // Recrear cada segmento y escribir su contenido
    for (int i = 0; i < list_size(segmentos_swap); i++) {
        t_segmento_swappeado* ss = list_get(segmentos_swap, i);

        if (crear_segmento(proc->tabla_segmentos, ss->id_segmento, ss->tamanio) == -1) {
            pthread_mutex_unlock(&mutex_memoria);
            return -1; // no debería pasar si hay_espacio_total dio true y hay hueco
        }
        t_segmento* seg = buscar_segmento(proc->tabla_segmentos, ss->id_segmento);

        // Reensamblar el contenido desde los bloques de SWAP
        void* datos = malloc(ss->tamanio);
        uint32_t leidos = 0;
        for (int b = 0; b < list_size(ss->bloques); b++) {
            int* pb = list_get(ss->bloques, b);
            void* bloque = swap_leer_bloque(*pb);
            uint32_t resto = ss->tamanio - leidos;
            uint32_t a_copiar = (resto < swap_block_size) ? resto : swap_block_size;
            if (bloque != NULL) { memcpy((char*)datos + leidos, bloque, a_copiar); free(bloque); }
            leidos += a_copiar;
        }
        escribir_en_sticks(seg->base, datos, ss->tamanio);
        free(datos);
    }

    pthread_mutex_unlock(&mutex_memoria);

    // Liberar los bloques en el SWAP y borrar la entrada de tabla_swap.
    liberar_swap_de_proceso(pid);

    log_info(logger, "## PID: %d - Proceso Des-suspendido (SWAP -> memoria)", pid);
    return 0;
}

// --- Atención CPU ---

void* atender_cpu(void* arg) {
    int fd_cpu = *(int*)arg;
    free(arg);
    log_info(logger, "Hilo de CPU iniciado - FD: %d", fd_cpu);

    while (true) {
        t_op_code operacion = recibir_operacion(fd_cpu);
        if (operacion == -1) {
            log_info(logger, "CPU desconectada - FD: %d", fd_cpu);
            break;
        }

        switch (operacion) {
            case PETICION_INSTRUCCION: {
                int size;
                void* buffer = recibir_buffer(&size, fd_cpu);
                int offset = 0, pid;
                uint32_t pc;
                memcpy(&pid, (char*)buffer + offset, sizeof(int)); offset += sizeof(int);
                memcpy(&pc, (char*)buffer + offset, sizeof(uint32_t));
                free(buffer);

                usleep(instruction_delay * 1000);
                char* instruccion = obtener_instruccion(pid, pc);

                if (instruccion != NULL) {
                    log_info(logger, "## PID: %d - Obtener instrucción: %u - Instrucción: %s", pid, pc, instruccion);
                    enviar_instruccion(fd_cpu, instruccion);
                } else {
                    log_error(logger, "## PID: %d - Instrucción no encontrada en PC: %u", pid, pc);
                    enviar_instruccion(fd_cpu, "");
                }
                break;
            }

            case PEDIR_CONTEXTO: {
                int size;
                void* buffer = recibir_buffer(&size, fd_cpu);
                int pid;
                memcpy(&pid, buffer, sizeof(int));
                free(buffer);

                t_proceso_memoria* proc = buscar_proceso(pid);
                t_paquete* paquete = crear_paquete(RESPUESTA_CONTEXTO);
                if (proc != NULL) {
                    // Formato unificado con la CPU:
                    // [contexto/registros][cantidad_segmentos][segmentos...]
                    agregar_a_paquete(paquete, proc->contexto, sizeof(t_contexto));

                    int cant = list_size(proc->tabla_segmentos);
                    agregar_a_paquete(paquete, &cant, sizeof(int));
                    for (int i = 0; i < cant; i++) {
                        t_segmento* seg = list_get(proc->tabla_segmentos, i);
                        // La CPU espera {int id; uint32_t base; uint32_t tamanio}
                        // que coincide con t_segmento de memoria_usuario.h
                        agregar_a_paquete(paquete, seg, sizeof(t_segmento));
                    }
                } else {
                    int cant = 0;
                    // igual mandamos un contexto vacío + 0 segmentos para no romper el parseo
                    t_contexto vacio;
                    memset(&vacio, 0, sizeof(t_contexto));
                    agregar_a_paquete(paquete, &vacio, sizeof(t_contexto));
                    agregar_a_paquete(paquete, &cant, sizeof(int));
                }
                enviar_paquete(paquete, fd_cpu);
                eliminar_paquete(paquete);
                break;
            }

            case ACTUALIZAR_CONTEXTO: {
                int size;
                void* buffer = recibir_buffer(&size, fd_cpu);
                int offset = 0, pid;
                memcpy(&pid, (char*)buffer + offset, sizeof(int)); offset += sizeof(int);

                t_proceso_memoria* proc = buscar_proceso(pid);
                if (proc != NULL) {
                    memcpy(proc->contexto, (char*)buffer + offset, sizeof(t_contexto));
                }
                free(buffer);
                enviar_respuesta_ok_paquete(fd_cpu, RESPUESTA_OK);
                break;
            }

            case CREAR_SEGMENTO: {
                int size;
                void* buffer = recibir_buffer(&size, fd_cpu);
                int offset = 0, pid, id_seg;
                uint32_t tamanio;
                memcpy(&pid, (char*)buffer + offset, sizeof(int)); offset += sizeof(int);
                memcpy(&id_seg, (char*)buffer + offset, sizeof(int)); offset += sizeof(int);
                memcpy(&tamanio, (char*)buffer + offset, sizeof(uint32_t));
                free(buffer);

                t_proceso_memoria* proc = buscar_proceso(pid);
                if (proc == NULL) { enviar_respuesta_ok_paquete(fd_cpu, RESPUESTA_SEG_FAULT); break; }

                pthread_mutex_lock(&mutex_memoria);

                if (hay_hueco_contiguo(tamanio)) {
                    crear_segmento(proc->tabla_segmentos, id_seg, tamanio);
                    pthread_mutex_unlock(&mutex_memoria);
                    log_info(logger, "## PID: %d - Segmento Creado %d - Tamaño: %u", pid, id_seg, tamanio);
                    enviar_respuesta_ok_paquete(fd_cpu, RESPUESTA_OK);
                } else if (hay_espacio_total(tamanio)) {
                    pthread_mutex_unlock(&mutex_memoria);
                    compactar(fd_cpu);
                    pthread_mutex_lock(&mutex_memoria);
                    crear_segmento(proc->tabla_segmentos, id_seg, tamanio);
                    pthread_mutex_unlock(&mutex_memoria);
                    log_info(logger, "## PID: %d - Segmento Creado %d - Tamaño: %u", pid, id_seg, tamanio);
                    enviar_respuesta_ok_paquete(fd_cpu, RESPUESTA_OK);
                } else {
                    pthread_mutex_unlock(&mutex_memoria);
                    log_error(logger, "## PID: %d - Sin espacio para segmento %d", pid, id_seg);
                    enviar_respuesta_ok_paquete(fd_cpu, RESPUESTA_SEG_FAULT);
                }
                break;
            }

            case ELIMINAR_SEGMENTO: {
                int size;
                void* buffer = recibir_buffer(&size, fd_cpu);
                int offset = 0, pid, id_seg;
                memcpy(&pid, (char*)buffer + offset, sizeof(int)); offset += sizeof(int);
                memcpy(&id_seg, (char*)buffer + offset, sizeof(int));
                free(buffer);

                t_proceso_memoria* proc = buscar_proceso(pid);
                if (proc != NULL) {
                    pthread_mutex_lock(&mutex_memoria);
                    eliminar_segmento(proc->tabla_segmentos, id_seg);
                    pthread_mutex_unlock(&mutex_memoria);
                }
                enviar_respuesta_ok_paquete(fd_cpu, RESPUESTA_OK);
                break;
            }

            case PETICION_LECTURA_A_MEMORIA: {
                int size;
                void* buffer = recibir_buffer(&size, fd_cpu);
                int offset = 0, pid;
                uint32_t dir_logica, tamanio;
                memcpy(&pid, (char*)buffer + offset, sizeof(int)); offset += sizeof(int);
                memcpy(&dir_logica, (char*)buffer + offset, sizeof(uint32_t)); offset += sizeof(uint32_t);
                memcpy(&tamanio, (char*)buffer + offset, sizeof(uint32_t));
                free(buffer);

                uint32_t dir_fisica = dir_logica;

                pthread_mutex_lock(&mutex_memoria);
                void* datos = leer_de_sticks(dir_fisica, tamanio);
                pthread_mutex_unlock(&mutex_memoria);

                log_info(logger, "## PID: %d - Lectura - Dir. Física: %u - Tamaño: %u", pid, dir_fisica, tamanio);

                t_paquete* paquete = crear_paquete(RESPUESTA_TEXTO_MEMORIA);
                if (datos != NULL) {
                    agregar_a_paquete(paquete, datos, tamanio);
                    free(datos);
                }
                enviar_paquete(paquete, fd_cpu);
                eliminar_paquete(paquete);
                break;
            }

            case PETICION_ESCRITURA_A_MEMORIA: {
                int size;
                void* buffer = recibir_buffer(&size, fd_cpu);
                int offset = 0, pid;
                uint32_t dir_logica, tamanio;
                memcpy(&pid, (char*)buffer + offset, sizeof(int)); offset += sizeof(int);
                memcpy(&dir_logica, (char*)buffer + offset, sizeof(uint32_t)); offset += sizeof(uint32_t);
                memcpy(&tamanio, (char*)buffer + offset, sizeof(uint32_t)); offset += sizeof(uint32_t);
                void* datos = malloc(tamanio);
                memcpy(datos, (char*)buffer + offset, tamanio);
                free(buffer);

                uint32_t dir_fisica = dir_logica;

                pthread_mutex_lock(&mutex_memoria);
                escribir_en_sticks(dir_fisica, datos, tamanio);
                pthread_mutex_unlock(&mutex_memoria);
                free(datos);

                log_info(logger, "## PID: %d - Escritura - Dir. Física: %u - Tamaño: %u", pid, dir_fisica, tamanio);
                enviar_respuesta_ok_paquete(fd_cpu, RESPUESTA_OK_MEMORIA);
                break;
            }

            case OBTENER_INFO_STICK: {
                int size;
                void* buffer = recibir_buffer(&size, fd_cpu);
                uint32_t dir_fisica;
                memcpy(&dir_fisica, buffer, sizeof(uint32_t));
                free(buffer);

                char* ip = NULL;
                char* puerto = NULL;
                uint32_t base_stick = 0;
                uint32_t tam_stick = 0;

                pthread_mutex_lock(&mutex_memoria);
                bool encontrado = obtener_info_stick(dir_fisica, &ip, &puerto, &base_stick, &tam_stick);
                pthread_mutex_unlock(&mutex_memoria);

                t_paquete* paquete = crear_paquete(RESPUESTA_OK); 
                if (encontrado) {
                    int len_ip = strlen(ip) + 1;
                    int len_puerto = strlen(puerto) + 1;
                    agregar_a_paquete(paquete, &len_ip, sizeof(int));
                    agregar_a_paquete(paquete, ip, len_ip);
                    agregar_a_paquete(paquete, &len_puerto, sizeof(int));
                    agregar_a_paquete(paquete, puerto, len_puerto);
                    agregar_a_paquete(paquete, &base_stick, sizeof(uint32_t));
                    agregar_a_paquete(paquete, &tam_stick, sizeof(uint32_t));
                }
                enviar_paquete(paquete, fd_cpu);
                eliminar_paquete(paquete);
                break;
            }

            default:
                log_error(logger, "Operación desconocida de CPU: %d", operacion);
                break;
        }
    }
    close(fd_cpu);
    return NULL;
}

// --- Atención Scheduler ---

void* atender_scheduler(void* arg) {
    int fd_scheduler = *(int*)arg;
    free(arg);
    log_info(logger, "Hilo de Kernel Scheduler iniciado - FD: %d", fd_scheduler);

    while (true) {
        t_op_code operacion = recibir_operacion(fd_scheduler);
        if (operacion == -1) {
            log_info(logger, "Kernel Scheduler desconectado");
            break;
        }

        switch (operacion) {
            case CREAR_SEGMENTO: {
                int size;
                void* buffer = recibir_buffer(&size, fd_scheduler);
                int offset = 0, pid, id_seg;
                uint32_t tamanio;
                memcpy(&pid, (char*)buffer + offset, sizeof(int)); offset += sizeof(int);
                memcpy(&id_seg, (char*)buffer + offset, sizeof(int)); offset += sizeof(int);
                memcpy(&tamanio, (char*)buffer + offset, sizeof(uint32_t));
                free(buffer);

                t_proceso_memoria* proc = buscar_proceso(pid);
                if (proc == NULL) { enviar_respuesta_ok_paquete(fd_scheduler, RESPUESTA_SEG_FAULT); break; }

                pthread_mutex_lock(&mutex_memoria);
                if (hay_hueco_contiguo(tamanio)) {
                    crear_segmento(proc->tabla_segmentos, id_seg, tamanio);
                    pthread_mutex_unlock(&mutex_memoria);
                    log_info(logger, "## PID: %d - Segmento Creado %d - Tamaño: %u", pid, id_seg, tamanio);
                    enviar_respuesta_ok_paquete(fd_scheduler, RESPUESTA_OK);
                } else if (hay_espacio_total(tamanio)) {
                    pthread_mutex_unlock(&mutex_memoria);
                    compactar(fd_scheduler);
                    pthread_mutex_lock(&mutex_memoria);
                    crear_segmento(proc->tabla_segmentos, id_seg, tamanio);
                    pthread_mutex_unlock(&mutex_memoria);
                    log_info(logger, "## PID: %d - Segmento Creado %d - Tamaño: %u", pid, id_seg, tamanio);
                    enviar_respuesta_ok_paquete(fd_scheduler, RESPUESTA_OK);
                } else {
                    pthread_mutex_unlock(&mutex_memoria);
                    log_error(logger, "## PID: %d - Sin espacio para segmento %d", pid, id_seg);
                    enviar_respuesta_ok_paquete(fd_scheduler, RESPUESTA_SEG_FAULT);
                }
                break;
            }

            case ELIMINAR_SEGMENTO: {
                int size;
                void* buffer = recibir_buffer(&size, fd_scheduler);
                int offset = 0, pid, id_seg;
                memcpy(&pid, (char*)buffer + offset, sizeof(int)); offset += sizeof(int);
                memcpy(&id_seg, (char*)buffer + offset, sizeof(int));
                free(buffer);

                t_proceso_memoria* proc = buscar_proceso(pid);
                if (proc != NULL) {
                    pthread_mutex_lock(&mutex_memoria);
                    eliminar_segmento(proc->tabla_segmentos, id_seg);
                    pthread_mutex_unlock(&mutex_memoria);

                    // Se liberó memoria: avisar al Scheduler para que intente des-suspender.
                    notificar_memoria_disponible();
                }
                enviar_respuesta_ok_paquete(fd_scheduler, RESPUESTA_OK);
                break;
            }

            case CREAR_PROCESO: {
                int size;
                void* buffer = recibir_buffer(&size, fd_scheduler);
                int offset = 0, pid, path_len;
                memcpy(&pid, (char*)buffer + offset, sizeof(int)); offset += sizeof(int);
                memcpy(&path_len, (char*)buffer + offset, sizeof(int)); offset += sizeof(int);
                char* path = malloc(path_len);
                memcpy(path, (char*)buffer + offset, path_len);
                km_crear_proceso(pid, path);
                free(path);
                free(buffer);
                enviar_respuesta_ok_paquete(fd_scheduler, RESPUESTA_OK);
                break;
            }

            case FINALIZAR_PROCESO: {
                int size;
                void* buffer = recibir_buffer(&size, fd_scheduler);
                int pid;
                memcpy(&pid, buffer, sizeof(int));
                free(buffer);

                t_proceso_memoria* proc = buscar_proceso(pid);
                if (proc != NULL) {
                    pthread_mutex_lock(&mutex_memoria);
                    liberar_todos_los_segmentos(proc->tabla_segmentos);
                    pthread_mutex_unlock(&mutex_memoria);

                    // Si el proceso estaba suspendido, liberar también sus bloques de SWAP.
                    liberar_swap_de_proceso(pid);

                    pthread_mutex_lock(&mutex_procesos);
                    list_remove_element(lista_procesos, proc);
                    pthread_mutex_unlock(&mutex_procesos);

                    list_destroy_and_destroy_elements(proc->instrucciones, free);
                    list_destroy(proc->tabla_segmentos);
                    free(proc->contexto);
                    free(proc);

                    // Se liberó memoria: avisar al Scheduler para que intente des-suspender.
                    notificar_memoria_disponible();
                }
                enviar_respuesta_ok_paquete(fd_scheduler, RESPUESTA_OK);
                break;
            }

            case SUSPENDER_PROCESO: {
                int size;
                void* buffer = recibir_buffer(&size, fd_scheduler);
                int pid;
                memcpy(&pid, buffer, sizeof(int));
                free(buffer);

                suspender_proceso(pid);
                enviar_respuesta_ok_paquete(fd_scheduler, RESPUESTA_OK);
                break;
            }

            case DESUSPENDER_PROCESO: {
                int size;
                void* buffer = recibir_buffer(&size, fd_scheduler);
                int pid;
                memcpy(&pid, buffer, sizeof(int));
                free(buffer);

                int r = desuspender_proceso(pid);
                enviar_respuesta_ok_paquete(fd_scheduler,
                    (r == 0) ? RESPUESTA_OK_DESUSPENSION : RESPUESTA_ERROR_DESUSPENSION);
                break;
            }

            case PETICION_ESPACIO_LIBRE: {
                int size;
                void* buffer = recibir_buffer(&size, fd_scheduler);
                free(buffer);

                pthread_mutex_lock(&mutex_memoria);
                uint32_t libre = obtener_espacio_libre();
                pthread_mutex_unlock(&mutex_memoria);

                t_paquete* paquete = crear_paquete(RESPUESTA_ESPACIO_LIBRE);
                agregar_a_paquete(paquete, &libre, sizeof(uint32_t));
                enviar_paquete(paquete, fd_scheduler);
                eliminar_paquete(paquete);
                break;
            }

            case PETICION_LECTURA_A_MEMORIA: {
                int size;
                void* buffer = recibir_buffer(&size, fd_scheduler);
                int offset = 0, pid;
                uint32_t dir_logica, tamanio;
                memcpy(&pid, (char*)buffer + offset, sizeof(int)); offset += sizeof(int);
                memcpy(&dir_logica, (char*)buffer + offset, sizeof(uint32_t)); offset += sizeof(uint32_t);
                memcpy(&tamanio, (char*)buffer + offset, sizeof(uint32_t));
                free(buffer);

                // La CPU manda dir lógica: traducimos acá, con la tabla vigente.
                // Si el segmento se movió por suspensión, la base ya es la nueva.
                pthread_mutex_lock(&mutex_memoria);
                t_proceso_memoria* proc = buscar_proceso(pid);
                uint32_t dir_fisica = 0;
                int trad = (proc != NULL)
                    ? traducir_direccion(proc, dir_logica, tamanio, &dir_fisica)
                    : -1;
                void* datos = (trad == 0) ? leer_de_sticks(dir_fisica, tamanio) : NULL;
                pthread_mutex_unlock(&mutex_memoria);

                log_info(logger, "## PID: %d - Lectura - Dir. Física: %u - Tamaño: %u", pid, dir_fisica, tamanio);

                t_paquete* paquete = crear_paquete(RESPUESTA_TEXTO_MEMORIA);
                if (datos != NULL) { agregar_a_paquete(paquete, datos, tamanio); free(datos); }
                enviar_paquete(paquete, fd_scheduler);
                eliminar_paquete(paquete);
                break;
            }

            case PETICION_ESCRITURA_A_MEMORIA: {
                int size;
                void* buffer = recibir_buffer(&size, fd_scheduler);
                int offset = 0, pid;
                uint32_t dir_logica, tamanio;
                memcpy(&pid, (char*)buffer + offset, sizeof(int)); offset += sizeof(int);
                memcpy(&dir_logica, (char*)buffer + offset, sizeof(uint32_t)); offset += sizeof(uint32_t);
                memcpy(&tamanio, (char*)buffer + offset, sizeof(uint32_t)); offset += sizeof(uint32_t);
                void* datos = malloc(tamanio);
                memcpy(datos, (char*)buffer + offset, tamanio);
                free(buffer);

                // La CPU manda dir lógica: traducimos acá, con la tabla vigente.
                // Si el segmento se movió por suspensión, la base ya es la nueva.
                pthread_mutex_lock(&mutex_memoria);
                t_proceso_memoria* proc = buscar_proceso(pid);
                uint32_t dir_fisica = 0;
                int trad = (proc != NULL)
                    ? traducir_direccion(proc, dir_logica, tamanio, &dir_fisica)
                    : -1;
                if (trad == 0) escribir_en_sticks(dir_fisica, datos, tamanio);
                pthread_mutex_unlock(&mutex_memoria);
                free(datos);

                log_info(logger, "## PID: %d - Escritura - Dir. Física: %u - Tamaño: %u", pid, dir_fisica, tamanio);
                enviar_respuesta_ok_paquete(fd_scheduler, RESPUESTA_OK_MEMORIA);
                break;
            }

            default:
                log_error(logger, "Operación desconocida del Scheduler: %d", operacion);
                break;
        }
    }
    close(fd_scheduler);
    return NULL;
}

// --- Atención Memory Stick y SWAP ---

void* atender_memory_stick(void* arg) {
    int fd_stick = *(int*)arg;
    free(arg);
    log_info(logger, "Hilo de Memory Stick iniciado - FD: %d", fd_stick);
    return NULL;
}

void* atender_swap(void* arg) {
    int fd_swap = *(int*)arg;
    free(arg);
    log_info(logger, "Hilo de SWAP iniciado - FD: %d", fd_swap);

    // El SWAP manda un único mensaje al conectarse (HANDSHAKE_SWAP con su
    // tamaño total y tamaño de bloque). Lo leemos acá y el hilo termina:
    // el socket queda disponible para las operaciones sincrónicas de
    // suspensión/des-suspensión (protegidas con mutex_swap). Si este hilo
    // siguiera leyendo en loop, se robaría esas respuestas.
    t_op_code operacion = recibir_operacion(fd_swap);
    if (operacion == HANDSHAKE_SWAP) {
        int size;
        void* buffer = recibir_buffer(&size, fd_swap);
        if (buffer != NULL && size >= (int)(2 * sizeof(uint32_t))) {
            memcpy(&swap_tamanio_total, buffer, sizeof(uint32_t));
            memcpy(&swap_block_size, (char*)buffer + sizeof(uint32_t), sizeof(uint32_t));
        }
        free(buffer);
        swap_cantidad_bloques = (swap_block_size > 0) ? swap_tamanio_total / swap_block_size : 0;
        log_info(logger, "## SWAP: %u bytes totales, bloques de %u (%u bloques)",
                 swap_tamanio_total, swap_block_size, swap_cantidad_bloques);
    } else {
        log_warning(logger, "SWAP: se esperaba HANDSHAKE_SWAP y llegó %d", operacion);
    }
    return NULL;
}

// --- Conexiones ---

void* esperar_conexiones(void* arg) {
    int socket_servidor = *(int*)arg;

    while (true) {
        int socket_cliente = esperar_cliente(socket_servidor, logger);
        if (socket_cliente == -1) continue;

        t_tipo_modulo tipo = recibir_handshake(socket_cliente);
        int* fd_para_hilo = malloc(sizeof(int));
        *fd_para_hilo = socket_cliente;
        pthread_t hilo;

        // La 2da conexión del scheduler es sólo para recibir notificaciones
        // que inicia el KM (no lleva hilo lector propio del lado del KM).
        if (tipo == HANDSHAKE_NOTIFICACIONES) {
            socket_scheduler_notif = socket_cliente;
            log_info(logger, "## Canal de notificaciones con Scheduler establecido - FD: %d", socket_cliente);
            enviar_handshake_ok(socket_cliente);
            free(fd_para_hilo);
            continue;
        }

        switch (tipo) {
            case MODULO_CPU: {
                enviar_handshake_ok(socket_cliente);
                // La CPU manda su identificador después del handshake
                // (necesario para el log mínimo obligatorio)
                int id_cpu = -1;
                recibir_datos(socket_cliente, &id_cpu, sizeof(int));
                log_info(logger, "## CPU %d Conectada", id_cpu);
                pthread_create(&hilo, NULL, atender_cpu, fd_para_hilo);
                pthread_detach(hilo);
                break;
            }

            case MODULO_MEMORY_STICK: {
                // [FIX VM] El enviar_handshake del stick bloquea esperando el OK
                // antes de mandar su tamaño. Si leemos primero, deadlock.
                enviar_handshake_ok(socket_cliente);

                // [FIX VM] Ahora el stick manda el tamanio por socket, enviar paquete usaba op_code,y el stick estaba mandando t_tipo_modulo
                uint32_t tam_stick = 0;
                recibir_datos(socket_cliente, &tam_stick, sizeof(uint32_t));

                int len_ip, len_puerto;
                recibir_datos(socket_cliente, &len_ip, sizeof(int));
                char* ip = malloc(len_ip);
                recibir_datos(socket_cliente, ip, len_ip);
                recibir_datos(socket_cliente, &len_puerto, sizeof(int));
                char* puerto_stick = malloc(len_puerto);
                recibir_datos(socket_cliente, puerto_stick, len_puerto);

                pthread_mutex_lock(&mutex_memoria);
                agregar_memory_stick(socket_cliente, tam_stick, ip, puerto_stick);
                pthread_mutex_unlock(&mutex_memoria);

                log_info(logger, "## Memory Stick de %u bytes Conectada", tam_stick);
                free(ip);
                free(puerto_stick);

                // Notificar al Scheduler que hay más memoria disponible
                // (dispara la revisión de des-suspensión en mediano plazo)
                pthread_mutex_lock(&mutex_scheduler);
                if (socket_scheduler_notif != -1) {
                    enviar_respuesta_ok_paquete(socket_scheduler_notif, NOTIFICAR_NUEVA_MEMORIA);
                }
                pthread_mutex_unlock(&mutex_scheduler);

                pthread_create(&hilo, NULL, atender_memory_stick, fd_para_hilo);
                pthread_detach(hilo);
                break;
            }

            case MODULO_KERNEL_SCHEDULER:
                socket_scheduler = socket_cliente;
                log_info(logger, "## Kernel Scheduler Conectado - FD del socket: %d", socket_cliente);
                enviar_handshake_ok(socket_cliente);
                pthread_create(&hilo, NULL, atender_scheduler, fd_para_hilo);
                pthread_detach(hilo);
                break;

            case MODULO_SWAP:
                socket_swap = socket_cliente;
                log_info(logger, "## SWAP Conectado - FD del socket: %d", socket_cliente);
                enviar_handshake_ok(socket_cliente);
                pthread_create(&hilo, NULL, atender_swap, fd_para_hilo);
                pthread_detach(hilo);
                break;


            default:
                log_error(logger, "Handshake desconocido, cerrando conexión");
                close(socket_cliente);
                free(fd_para_hilo);
                break;
        }
    }
    return NULL;
}

// --- Main ---

int main(int argc, char* argv[]) {
    signal(SIGPIPE, SIG_IGN);
    if (argc < 2) {
        printf("Uso: ./bin/kernel_memory [Archivo Config]\n");
        return EXIT_FAILURE;
    }

    config = config_create(argv[1]);
    if (config == NULL) {
        printf("Error: no se pudo leer el archivo de configuración %s\n", argv[1]);
        return EXIT_FAILURE;
    }

    char* log_level = config_get_string_value(config, "LOG_LEVEL");
    logger = log_create("kernel_memory.log", "KERNEL_MEMORY", true, log_level_from_string(log_level));

    log_info(logger, "Iniciando Kernel Memory");

    scripts_basepath = config_get_string_value(config, "SCRIPTS_BASEPATH");
    instruction_delay = config_get_int_value(config, "INSTRUCTION_DELAY");
    compaction_delay = config_get_int_value(config, "COMPACTION_DELAY");
    segment_max_size = config_get_int_value(config, "SEGMENT_MAX_SIZE");

    char* estrategia_str = config_get_string_value(config, "ALLOCATION_STRATEGY");
    t_estrategia estrategia = (strcmp(estrategia_str, "WORST") == 0) ? WORST_FIT : BEST_FIT;

    lista_procesos = list_create();
    pthread_mutex_init(&mutex_procesos, NULL);
    pthread_mutex_init(&mutex_memoria, NULL);
    pthread_mutex_init(&mutex_scheduler, NULL);
    pthread_mutex_init(&mutex_swap, NULL);
    pthread_mutex_init(&mutex_tabla_swap, NULL);
    tabla_swap = dictionary_create();

    memoria_usuario_init(estrategia, logger);

    socket_scheduler = -1;
    socket_scheduler_notif = -1;
    socket_swap = -1;

    char* puerto = config_get_string_value(config, "PUERTO_ESCUCHA");
    int socket_servidor = crear_servidor(puerto, logger);
    if (socket_servidor == -1) {
        log_error(logger, "No se pudo crear el servidor");
        return EXIT_FAILURE;
    }

    pthread_t hilo_conexiones;
    pthread_create(&hilo_conexiones, NULL, esperar_conexiones, &socket_servidor);

    log_info(logger, "Kernel Memory listo, esperando conexiones...");

    pthread_join(hilo_conexiones, NULL);

    close(socket_servidor);
    log_destroy(logger);
    config_destroy(config);
    return EXIT_SUCCESS;
}
