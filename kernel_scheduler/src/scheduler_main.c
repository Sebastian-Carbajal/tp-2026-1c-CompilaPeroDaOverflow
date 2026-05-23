#include <stdlib.h>
#include <stdio.h>
#include <commons/log.h>
#include <commons/config.h>
#include <utils/utils.h>
#include <utils/conexion.h>
#include <pthread.h>
#include <unistd.h>
#include <signal.h>
#include "scheduler_main.h"
#include "planificadores/planificador_largo_plazo.h"
#include "planificadores/planificador_corto_plazo.h"
#include "conexiones_scheduler/conexion_con_cpu.h"
#include "conexiones_scheduler/conexion_con_io.h"
#include "mutex_scheduler.h"

t_log* logger_scheduler;
t_config* config_scheduler;
t_list *cola_new   = NULL;
t_list *cola_ready = NULL;
t_list *cola_exec  = NULL;
t_list *cola_block = NULL;

t_dictionary* diccionario_mutex = NULL;
t_dictionary* diccionario_io = NULL;

pthread_mutex_t mutex_new  = PTHREAD_MUTEX_INITIALIZER;
pthread_mutex_t mutex_ready = PTHREAD_MUTEX_INITIALIZER;
pthread_mutex_t mutex_exec  = PTHREAD_MUTEX_INITIALIZER;
pthread_mutex_t mutex_block = PTHREAD_MUTEX_INITIALIZER;
pthread_cond_t  cond_largo_plazo = PTHREAD_COND_INITIALIZER;
pthread_cond_t  cond_corto_plazo = PTHREAD_COND_INITIALIZER;


int socket_cpu_global = -1;
int socket_memoria_global = -1;

void* hilo_atender_conexiones(void* arg);

int main(int argc, char* argv[]) {

    cola_new  = list_create();
    cola_ready = list_create();
    cola_exec  = list_create();
    cola_block = list_create();

    diccionario_mutex = dictionary_create();
    diccionario_io = dictionary_create();

    signal(SIGPIPE, SIG_IGN); //para que funque el poder conectar múltiples cpu

    logger_scheduler = iniciar_logger("kernel_scheduler.log", "SCHEDULER", "INFO");
    config_scheduler = crear_config("kernel_scheduler.config");

    char* ip_memoria = config_get_string_value(config_scheduler, "IP_MEMORIA");
    char* puerto_memoria = config_get_string_value(config_scheduler, "PUERTO_MEMORIA");
    char* puerto_escucha = config_get_string_value(config_scheduler, "PUERTO_ESCUCHA");


    socket_memoria_global = crear_conexion(ip_memoria, puerto_memoria, logger_scheduler);
    int socket_memoria = socket_memoria_global;
    
    if (socket_memoria != -1) {
        log_info(logger_scheduler, "Conectado a Kernel Memory");
        enviar_handshake(socket_memoria, MODULO_KERNEL_SCHEDULER);
    }

    pthread_t hilo_largo_plazo, hilo_corto_plazo;
    pthread_create(&hilo_largo_plazo,  NULL, planificador_largo_plazo, NULL);
    pthread_create(&hilo_corto_plazo,  NULL, planificador_corto_plazo, NULL); 


    int socket_servidor = crear_servidor(puerto_escucha, logger_scheduler);
    if(socket_servidor != -1) {
        pthread_t hilo_conexiones;
        int* fd_serv = malloc(sizeof(int));
        *fd_serv = socket_servidor;
        pthread_create(&hilo_conexiones, NULL, hilo_atender_conexiones, fd_serv);
        pthread_detach(hilo_conexiones);
    }

    // Esperamos a que al menos una CPU se conecte antes de inyectar proceso
    log_info(logger_scheduler, "Esperando a que se conecte al menos una CPU...");
    while(socket_cpu_global == -1) { usleep(100000); } // 100ms polling
    sleep(1); // dar tiempo a que el hilo de CPU termine de inicializarse

    log_info(logger_scheduler, "Inyectando proceso dummy para probar...");
    t_proceso* p = crear_proceso("/scripts/prueba.txt", 1, logger_scheduler);
    pthread_mutex_lock(&mutex_new);
    list_add(cola_new, p);
    pthread_mutex_unlock(&mutex_new);
    pthread_cond_signal(&cond_largo_plazo);

    // Evitamos que muera el main
    while(1) { sleep(10); }
    
    return EXIT_SUCCESS;
}

void* hilo_atender_conexiones(void* arg) {
    int socket_servidor = *(int*)arg;
    log_info(logger_scheduler, "Esperando conexiones de CPUs o IO");
    
    while(1) {
        int socket_cliente = esperar_cliente(socket_servidor, logger_scheduler);
        
        if (socket_cliente != -1) {
            t_tipo_modulo modulo_conectado = recibir_handshake(socket_cliente);
            
            if (modulo_conectado == MODULO_CPU) {
                log_info(logger_scheduler, "CPU Conectada");
                enviar_handshake_ok(socket_cliente);
                socket_cpu_global = socket_cliente; // Guardamos el socket para mandarle PIDs

                int* fd_cliente = malloc(sizeof(int));
                *fd_cliente = socket_cliente;

                pthread_t hilo_cpu;
                pthread_create(&hilo_cpu, NULL, atender_conexion_cpu, fd_cliente);
                pthread_detach(hilo_cpu); 
            }
            else if(modulo_conectado == MODULO_IO) {
                log_info(logger_scheduler, "I/O conectada");
                enviar_handshake_ok(socket_cliente);

                int* fd_io = malloc(sizeof(int));
                *fd_io = socket_cliente;

                pthread_t hilo_io;

                pthread_create(&hilo_io, NULL, atender_conexion_io, fd_io);
                pthread_detach(hilo_io);                
            }
        }
    }
    return NULL;
}
