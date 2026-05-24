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

t_log* logger;
t_config* config;

t_list* lista_sockets_cpu;
t_list* lista_sockets_memory_stick;
int socket_scheduler;
int socket_swap;

pthread_mutex_t mutex_lista_cpu;
pthread_mutex_t mutex_lista_memory_stick;

// --- Estructuras para procesos ---

typedef struct {
    int pid;
    t_list* instrucciones;
} t_proceso_memoria;

t_list* lista_procesos;
pthread_mutex_t mutex_procesos;

char* scripts_basepath;
int instruction_delay;

// --- Funciones de procesos ---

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
 

    FILE* archivo = fopen(path_completo, "r");
    if (archivo == NULL) {
        log_error(logger, "No se pudo abrir el archivo de instrucciones: %s", path_completo);
        return NULL;
    }

    t_list* instrucciones = list_create();
    char linea[256];

    while (fgets(linea, sizeof(linea), archivo) != NULL) {
        size_t len = strlen(linea);
        if (len > 0 && linea[len - 1] == '\n') {
            linea[len - 1] = '\0';
        }
        list_add(instrucciones, strdup(linea));
    }

    fclose(archivo);
    return instrucciones;
}

void km_crear_proceso(int pid, char* path_instrucciones) {
    t_proceso_memoria* nuevo = malloc(sizeof(t_proceso_memoria));
    nuevo->pid = pid;
    nuevo->instrucciones = cargar_instrucciones(path_instrucciones);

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

// --- Atención a clientes ---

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

                int offset = 0;
                int pid;
                uint32_t pc;

                memcpy(&pid, (char*)buffer + offset, sizeof(int));
                offset += sizeof(int);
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

            case PETICION_LECTURA_A_MEMORIA: {
                int size;
                void* buffer = recibir_buffer(&size, fd_cpu);
                free(buffer);
                log_info(logger, "Lectura de memoria (MOCK)");
                enviar_respuesta_ok_paquete(fd_cpu, RESPUESTA_OK_MEMORIA);
                break;
            }

            case PETICION_ESCRITURA_A_MEMORIA: {
                int size;
                void* buffer = recibir_buffer(&size, fd_cpu);
                free(buffer);
                log_info(logger, "Escritura de memoria (MOCK)");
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
            case PETICION_LECTURA_A_MEMORIA: {
                int size;
                void* buffer = recibir_buffer(&size, fd_scheduler);
                free(buffer);
                log_info(logger, "Lectura de memoria desde Scheduler (MOCK)");
                enviar_respuesta_ok_paquete(fd_scheduler, RESPUESTA_OK_MEMORIA);
                break;
            }

            case PETICION_ESCRITURA_A_MEMORIA: {
                int size;
                void* buffer = recibir_buffer(&size, fd_scheduler);
                free(buffer);
                log_info(logger, "Escritura de memoria desde Scheduler (MOCK)");
                enviar_respuesta_ok_paquete(fd_scheduler, RESPUESTA_OK_MEMORIA);
                break;
            }

            case CREAR_PROCESO: {
                int size;
                void* buffer = recibir_buffer(&size, fd_scheduler);
                
                int offset = 0;
                int pid;
                memcpy(&pid, (char*)buffer + offset, sizeof(int));
                offset += sizeof(int);
                
                int path_len;
                memcpy(&path_len, (char*)buffer + offset, sizeof(int));
                offset += sizeof(int);
                
                char* path = malloc(path_len);
                memcpy(path, (char*)buffer + offset, path_len);
                
                km_crear_proceso(pid, path);
                
                free(path);
                free(buffer);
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

void* atender_memory_stick(void* arg) {
    int fd_stick = *(int*)arg;
    free(arg);
    log_info(logger, "Hilo de Memory Stick iniciado - FD: %d", fd_stick);

    while (true) {
        t_op_code operacion = recibir_operacion(fd_stick);
        if (operacion == -1) {
            log_info(logger, "Memory Stick desconectada - FD: %d", fd_stick);
            break;
        }
    }

    close(fd_stick);
    return NULL;
}

void* atender_swap(void* arg) {
    int fd_swap = *(int*)arg;
    free(arg);

    uint32_t swap_tamanio_total;
    uint32_t swap_tamanio_bloque;

    log_info(logger, "Hilo de SWAP iniciado - FD: %d", fd_swap);

    while (true) {
        t_op_code operacion = recibir_operacion(fd_swap);
        if (operacion == -1) {
            log_info(logger, "SWAP desconectado - FD: %d", fd_swap);
            break;
        }
        switch(operacion){
            case HANDSHAKE_SWAP: {
                int size;
                void* buffer = recibir_buffer(&size, fd_swap);

                int offset = 0;
                memcpy(&swap_tamanio_total, buffer + offset, sizeof(uint32_t));
                offset += sizeof(uint32_t);
                memcpy(&swap_tamanio_bloque, buffer + offset, sizeof(uint32_t));

                free(buffer);

                log_info(logger, "Handshake especial recibido de SWAP");
                log_info(logger, "## Swap Total: %u -- Swap Bloque: %u", swap_tamanio_total, swap_tamanio_bloque);
                break;
            }

            default:
                log_error(logger, "Operación desconocida de SWAP: %d", operacion);
                break; 
        }
    }

    close(fd_swap);
    return NULL;
}

// --- Espera de conexiones ---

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
                pthread_mutex_lock(&mutex_lista_cpu);
                list_add(lista_sockets_cpu, fd_para_hilo);
                pthread_mutex_unlock(&mutex_lista_cpu);

                log_info(logger, "## CPU %d Conectada", list_size(lista_sockets_cpu));
                enviar_handshake_ok(socket_cliente);

                int* fd_cpu = malloc(sizeof(int));
                *fd_cpu = socket_cliente;
                pthread_create(&hilo, NULL, atender_cpu, fd_cpu);
                pthread_detach(hilo);
                break;

            case MODULO_MEMORY_STICK:
                pthread_mutex_lock(&mutex_lista_memory_stick);
                list_add(lista_sockets_memory_stick, fd_para_hilo);
                pthread_mutex_unlock(&mutex_lista_memory_stick);

                log_info(logger, "## Memory Stick Conectada");
                enviar_handshake_ok(socket_cliente);

                int* fd_stick = malloc(sizeof(int));
                *fd_stick = socket_cliente;
                pthread_create(&hilo, NULL, atender_memory_stick, fd_stick);
                pthread_detach(hilo);
                break;

            case MODULO_KERNEL_SCHEDULER:
                socket_scheduler = socket_cliente;
                log_info(logger, "## Kernel Scheduler Conectado - FD del socket: %d", socket_cliente);
                enviar_handshake_ok(socket_cliente);

                int* fd_sched = malloc(sizeof(int));
                *fd_sched = socket_cliente;
                pthread_create(&hilo, NULL, atender_scheduler, fd_sched);
                pthread_detach(hilo);
                free(fd_para_hilo);
                break;

            case MODULO_SWAP:
                socket_swap = socket_cliente;
                log_info(logger, "## SWAP Conectado - FD del socket: %d", socket_cliente);
                enviar_handshake_ok(socket_cliente);

                int* fd_swp = malloc(sizeof(int));
                *fd_swp = socket_cliente;
                pthread_create(&hilo, NULL, atender_swap, fd_swp);
                pthread_detach(hilo);
                free(fd_para_hilo);
                break;

            case MODULO_IO:
                log_info(logger, "## IO Conectada");
                enviar_handshake_ok(socket_cliente);

                int* fd_io = malloc(sizeof(int));
                *fd_io = socket_cliente;
                pthread_create(&hilo, NULL, atender_cpu, fd_io); // mismas operaciones
                pthread_detach(hilo);
                free(fd_para_hilo);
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
    if (logger == NULL) {
        printf("Error: no se pudo crear el logger\n");
        config_destroy(config);
        return EXIT_FAILURE;
    }

    log_info(logger, "Iniciando Kernel Memory");

    scripts_basepath = config_get_string_value(config, "SCRIPTS_BASEPATH");
    instruction_delay = config_get_int_value(config, "INSTRUCTION_DELAY");

    lista_procesos = list_create();
    pthread_mutex_init(&mutex_procesos, NULL);

    lista_sockets_cpu = list_create();
    lista_sockets_memory_stick = list_create();
    socket_scheduler = -1;
    socket_swap = -1;
    pthread_mutex_init(&mutex_lista_cpu, NULL);
    pthread_mutex_init(&mutex_lista_memory_stick, NULL);

    char* puerto = config_get_string_value(config, "PUERTO_ESCUCHA");
    int socket_servidor = crear_servidor(puerto, logger);
    if (socket_servidor == -1) {
        log_error(logger, "No se pudo crear el servidor");
        log_destroy(logger);
        config_destroy(config);
        return EXIT_FAILURE;
    }

    pthread_t hilo_conexiones;
    pthread_create(&hilo_conexiones, NULL, esperar_conexiones, &socket_servidor);

    log_info(logger, "Kernel Memory listo, esperando conexiones...");

    pthread_join(hilo_conexiones, NULL);

    close(socket_servidor);
    list_destroy(lista_procesos);
    list_destroy(lista_sockets_cpu);
    list_destroy(lista_sockets_memory_stick);
    pthread_mutex_destroy(&mutex_procesos);
    pthread_mutex_destroy(&mutex_lista_cpu);
    pthread_mutex_destroy(&mutex_lista_memory_stick);
    log_destroy(logger);
    config_destroy(config);

    return EXIT_SUCCESS;
}
