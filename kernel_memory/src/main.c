#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <pthread.h>
#include <unistd.h>
#include <commons/log.h>
#include <commons/config.h>
#include <commons/collections/list.h>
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

int socket_scheduler;
int socket_swap;
pthread_mutex_t mutex_scheduler;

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
        int size;
        void* buffer = recibir_buffer(&size, socket_stick);
        free(buffer);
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
        if (resp != RESPUESTA_OK_STICK) { free(resultado); return NULL; }

        int size;
        void* buffer = recibir_buffer(&size, socket_stick);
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

    // Pedir al scheduler que desaloje todas las CPUs
    pthread_mutex_lock(&mutex_scheduler);
    enviar_respuesta_ok_paquete(socket_scheduler, RESPUESTA_NECESITA_COMPACTACION);
    // Esperar confirmacion de desalojo
    t_op_code resp = recibir_operacion(socket_scheduler);
    int size;
    void* buffer = recibir_buffer(&size, socket_scheduler);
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

    // Mover cada segmento al inicio, contiguo
    uint32_t base_destino = 0;
    for (int i = 0; i < list_size(todos_segmentos); i++) {
        t_segmento* seg = list_get(todos_segmentos, i);
        if (seg->base != base_destino) {
            void* datos = leer_de_sticks(seg->base, seg->tamanio);
            if (datos != NULL) {
                escribir_en_sticks(base_destino, datos, seg->tamanio);
                free(datos);
            }
            seg->base = base_destino;
        }
        base_destino += seg->tamanio;
    }

    list_destroy(todos_segmentos);
    pthread_mutex_unlock(&mutex_procesos);
    pthread_mutex_unlock(&mutex_memoria);

    usleep(compaction_delay * 1000);
    log_info(logger, "## Fin de compactación");

    // Avisar al scheduler que termino
    pthread_mutex_lock(&mutex_scheduler);
    enviar_respuesta_ok_paquete(socket_scheduler, COMPACTACION_FINALIZADA);
    pthread_mutex_unlock(&mutex_scheduler);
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
                    agregar_a_paquete(paquete, proc->contexto, sizeof(t_contexto));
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

                t_proceso_memoria* proc = buscar_proceso(pid);
                uint32_t dir_fisica;
                if (proc == NULL || traducir_direccion(proc, dir_logica, tamanio, &dir_fisica) == -1) {
                    enviar_respuesta_ok_paquete(fd_cpu, RESPUESTA_SEG_FAULT);
                    break;
                }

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

                t_proceso_memoria* proc = buscar_proceso(pid);
                uint32_t dir_fisica;
                if (proc == NULL || traducir_direccion(proc, dir_logica, tamanio, &dir_fisica) == -1) {
                    free(datos);
                    enviar_respuesta_ok_paquete(fd_cpu, RESPUESTA_SEG_FAULT);
                    break;
                }

                pthread_mutex_lock(&mutex_memoria);
                escribir_en_sticks(dir_fisica, datos, tamanio);
                pthread_mutex_unlock(&mutex_memoria);
                free(datos);

                log_info(logger, "## PID: %d - Escritura - Dir. Física: %u - Tamaño: %u", pid, dir_fisica, tamanio);
                enviar_respuesta_ok_paquete(fd_cpu, RESPUESTA_OK_MEMORIA);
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

                    pthread_mutex_lock(&mutex_procesos);
                    list_remove_element(lista_procesos, proc);
                    pthread_mutex_unlock(&mutex_procesos);

                    list_destroy_and_destroy_elements(proc->instrucciones, free);
                    list_destroy(proc->tabla_segmentos);
                    free(proc->contexto);
                    free(proc);
                }
                enviar_respuesta_ok_paquete(fd_scheduler, RESPUESTA_OK);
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

                t_proceso_memoria* proc = buscar_proceso(pid);
                uint32_t dir_fisica;
                if (proc == NULL || traducir_direccion(proc, dir_logica, tamanio, &dir_fisica) == -1) {
                    enviar_respuesta_ok_paquete(fd_scheduler, RESPUESTA_SEG_FAULT);
                    break;
                }

                pthread_mutex_lock(&mutex_memoria);
                void* datos = leer_de_sticks(dir_fisica, tamanio);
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

                t_proceso_memoria* proc = buscar_proceso(pid);
                uint32_t dir_fisica;
                if (proc == NULL || traducir_direccion(proc, dir_logica, tamanio, &dir_fisica) == -1) {
                    free(datos);
                    enviar_respuesta_ok_paquete(fd_scheduler, RESPUESTA_SEG_FAULT);
                    break;
                }

                pthread_mutex_lock(&mutex_memoria);
                escribir_en_sticks(dir_fisica, datos, tamanio);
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
    while (true) {
        t_op_code operacion = recibir_operacion(fd_stick);
        if (operacion == -1) {
            log_info(logger, "Memory Stick desconectada - notificando corrupción");
            // CP final: notificar BSOD al scheduler
            break;
        }
    }
    close(fd_stick);
    return NULL;
}

void* atender_swap(void* arg) {
    int fd_swap = *(int*)arg;
    free(arg);
    log_info(logger, "Hilo de SWAP iniciado - FD: %d", fd_swap);
    while (true) {
        t_op_code operacion = recibir_operacion(fd_swap);
        if (operacion == -1) {
            log_info(logger, "SWAP desconectado - FD: %d", fd_swap);
            break;
        }
    }
    close(fd_swap);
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

        switch (tipo) {
            case MODULO_CPU:
                log_info(logger, "## CPU Conectada");
                enviar_handshake_ok(socket_cliente);
                pthread_create(&hilo, NULL, atender_cpu, fd_para_hilo);
                pthread_detach(hilo);
                break;

            case MODULO_MEMORY_STICK: {
                int size;
                void* buffer = recibir_buffer(&size, socket_cliente);
                uint32_t tam_stick = 0;
                if (buffer != NULL && size >= (int)sizeof(uint32_t)) {
                    memcpy(&tam_stick, buffer, sizeof(uint32_t));
                }
                free(buffer);

                pthread_mutex_lock(&mutex_memoria);
                agregar_memory_stick(socket_cliente, tam_stick);
                pthread_mutex_unlock(&mutex_memoria);

                log_info(logger, "## Memory Stick de %u bytes Conectada", tam_stick);
                enviar_handshake_ok(socket_cliente);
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

            case MODULO_IO:
                log_info(logger, "## IO Conectada");
                enviar_handshake_ok(socket_cliente);
                pthread_create(&hilo, NULL, atender_cpu, fd_para_hilo);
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

    memoria_usuario_init(estrategia, logger);

    socket_scheduler = -1;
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
