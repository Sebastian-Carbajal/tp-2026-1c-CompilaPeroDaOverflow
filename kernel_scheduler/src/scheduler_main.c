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


t_log* logger_scheduler;
t_config* config_scheduler;
t_list *cola_new   = NULL;
t_list *cola_ready = NULL;
t_list *cola_exec  = NULL;

pthread_mutex_t mutex_new  = PTHREAD_MUTEX_INITIALIZER;
pthread_mutex_t mutex_ready = PTHREAD_MUTEX_INITIALIZER;
pthread_mutex_t mutex_exec  = PTHREAD_MUTEX_INITIALIZER;
pthread_cond_t  cond_largo_plazo = PTHREAD_COND_INITIALIZER;
pthread_cond_t  cond_corto_plazo = PTHREAD_COND_INITIALIZER;


int main(int argc, char* argv[]) {

    cola_new  = list_create();
    cola_ready = list_create();
    cola_exec  = list_create();

    signal(SIGPIPE, SIG_IGN); //para que funque el poder conectar múltiples cpu

    logger_scheduler = iniciar_logger("kernel_scheduler.log", "SCHEDULER", "INFO");
    config_scheduler = crear_config("kernel_scheduler.config");

    char* ip_memoria = config_get_string_value(config_scheduler, "IP_MEMORIA");
    char* puerto_memoria = config_get_string_value(config_scheduler, "PUERTO_MEMORIA");
    char* puerto_escucha = config_get_string_value(config_scheduler, "PUERTO_ESCUCHA");
    char* algoritmo_planificacion = config_get_string_value(config_scheduler, "PLANIFICATION_ALGORITHM");

    int socket_memoria = crear_conexion(ip_memoria, puerto_memoria, logger_scheduler);
    
    if (socket_memoria != -1) {
        log_info(logger_scheduler, "Conectado a Kernel Memory");
        enviar_handshake(socket_memoria, MODULO_KERNEL_SCHEDULER);
    }

    pthread_t hilo_largo_plazo, hilo_corto_plazo;
    pthread_create(&hilo_largo_plazo,  NULL, planificador_largo_plazo, NULL);
    pthread_create(&hilo_corto_plazo,  NULL, planificador_corto_plazo, NULL); 


    int socket_servidor = crear_servidor(puerto_escucha, logger_scheduler);
    

    //ACA HABRIA QUE HACER UN HILO QUE SEA ATENDER CONEXIONES Y PONER TODA ESTA LOGICA AHI
    if (socket_servidor != -1) {
        log_info(logger_scheduler, "Esperando conexiones de CPUs o IO");
    
        while(1) {
            int socket_cliente = esperar_cliente(socket_servidor, logger_scheduler);
            
            if (socket_cliente != -1) {
                t_tipo_modulo modulo_conectado = recibir_handshake(socket_cliente);
                
                if (modulo_conectado == MODULO_CPU) {
                    log_info(logger_scheduler, "CPU Conectada");
                    enviar_handshake_ok(socket_cliente);

                    int* fd_cliente = malloc(sizeof(int));
                    *fd_cliente = socket_cliente;

                    pthread_t hilo_cpu;
                    pthread_create(&hilo_cpu, NULL, atender_conexion_cpu, fd_cliente);
                    pthread_detach(hilo_cpu); 
                }
                else if(modulo_conectado == MODULO_IO) {
                    log_info(logger_scheduler, "I/O conectada");
                    enviar_handshake_ok(socket_cliente);

//                    int* fd_io = malloc(sizeof(int));
//                    *fd_io = socket_cliente;

//                    pthread_t hilo_io;

//                    Crear función atender_conexion_io
//                    pthread_create(&hilo_io, NULL, //atender_conexion_io//, fd_io);
//                    pthread_detach(hilo_io); 

                }
            }
        }
    }
    
    config_destroy(config_scheduler);
    log_destroy(logger_scheduler);
    
    return EXIT_SUCCESS;
}
