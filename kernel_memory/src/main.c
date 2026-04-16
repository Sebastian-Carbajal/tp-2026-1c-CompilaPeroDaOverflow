#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <pthread.h>
#include <commons/log.h>
#include <commons/config.h>
#include <commons/collections/list.h>
#include <utils/conexion.h>
#include <utils/protocolo.h>

t_log* logger;
t_config* config;

t_list* lista_sockets_cpu;
t_list* lista_sockets_memory_stick;
int socket_scheduler;
int socket_swap;

pthread_mutex_t mutex_lista_cpu;
pthread_mutex_t mutex_lista_memory_stick;

void* atender_cpu(void* arg) {
    int fd_cpu = *(int*)arg;
    free(arg);
    log_info(logger, "Hilo de CPU iniciado - FD: %d", fd_cpu);
    return NULL;
}

void* atender_memory_stick(void* arg) {
    int fd_stick = *(int*)arg;
    free(arg);
    log_info(logger, "Hilo de Memory Stick iniciado - FD: %d", fd_stick);
    return NULL;
}

void* atender_scheduler(void* arg) {
    int fd_scheduler = *(int*)arg;
    free(arg);
    log_info(logger, "Hilo de Kernel Scheduler iniciado - FD: %d", fd_scheduler);
    return NULL;
}

void* atender_swap(void* arg) {
    int fd_swap = *(int*)arg;
    free(arg);
    log_info(logger, "Hilo de SWAP iniciado - FD: %d", fd_swap);
    return NULL;
}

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

            default:
                log_error(logger, "Handshake desconocido, cerrando conexión");
                close(socket_cliente);
                free(fd_para_hilo);
                break;
        }
    }

    return NULL;
}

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
    list_destroy(lista_sockets_cpu);
    list_destroy(lista_sockets_memory_stick);
    pthread_mutex_destroy(&mutex_lista_cpu);
    pthread_mutex_destroy(&mutex_lista_memory_stick);
    log_destroy(logger);
    config_destroy(config);

    return EXIT_SUCCESS;
}
