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
#include "planificadores/cpu_scheduler.h"

t_log* logger_scheduler;
t_config* config_scheduler;
t_list *cola_new   = NULL;
t_list *cola_ready = NULL;
t_list *cola_exec  = NULL;
t_list *cola_block = NULL;
t_list *colas_multinivel = NULL;
t_list* lista_cpus = NULL;


char* algoritmo_global = NULL;

char* algoritmo_global = NULL;
t_list* colas_multinivel = NULL;

t_dictionary* diccionario_mutex = NULL;
t_dictionary* diccionario_io = NULL;

pthread_mutex_t mutex_new  = PTHREAD_MUTEX_INITIALIZER;
pthread_mutex_t mutex_ready = PTHREAD_MUTEX_INITIALIZER;
pthread_mutex_t mutex_exec  = PTHREAD_MUTEX_INITIALIZER;
pthread_mutex_t mutex_block = PTHREAD_MUTEX_INITIALIZER;
pthread_cond_t  cond_largo_plazo = PTHREAD_COND_INITIALIZER;
pthread_cond_t  cond_corto_plazo = PTHREAD_COND_INITIALIZER;
pthread_mutex_t mutex_cpus = PTHREAD_MUTEX_INITIALIZER;


int socket_cpu_global = -1;
int socket_memoria_global = -1;

void* hilo_atender_conexiones(void* arg);

void inicializar_planificadores(void) {
    algoritmo_global = config_get_string_value(config_scheduler, "PLANIFICATION_ALGORITHM");

    if (strcmp(algoritmo_global, "CMN") == 0) {
        colas_multinivel = list_create();
    
        char** algoritmos_config = config_get_array_value(config_scheduler, "QUEUES_ALGORITHMS");

        int i = 0;
        while (algoritmos_config[i] != NULL) {
            t_cola_multinivel* nueva_cola = malloc(sizeof(t_cola_multinivel));
            
            nueva_cola->nivel_prioridad = i; 
            nueva_cola->algoritmo = string_duplicate(algoritmos_config[i]);
            nueva_cola->procesos_ready = list_create(); 
            pthread_mutex_init(&(nueva_cola->mutex_cola), NULL);
            
            list_add(colas_multinivel, nueva_cola);
            i++;
        }

        log_info(logger_scheduler, "Planificador CMN inicializado con %d niveles de prioridad", i);
     } else {
        log_info(logger_scheduler, "Planificador inicializado en modo %s (Usando cola_ready única)", algoritmo_global);
    
     }

    pthread_t hilo_largo_plazo, hilo_corto_plazo;
    pthread_create(&hilo_largo_plazo,  NULL, planificador_largo_plazo, NULL);
    pthread_create(&hilo_corto_plazo,  NULL, planificador_corto_plazo, NULL); 

    pthread_detach(hilo_largo_plazo);
    pthread_detach(hilo_corto_plazo);
}


int main(int argc, char* argv[]) {

    cola_new  = list_create();
    cola_ready = list_create();
    cola_exec  = list_create();
    cola_block = list_create();
    lista_cpus = list_create();

    diccionario_mutex = dictionary_create();
    diccionario_io = dictionary_create();

    signal(SIGPIPE, SIG_IGN); //para que funque el poder conectar múltiples cpu

    logger_scheduler = iniciar_logger("kernel_scheduler/kernel_scheduler.log", "SCHEDULER", "INFO");
    config_scheduler = crear_config(argv[1]);

    char* ip_memoria = config_get_string_value(config_scheduler, "IP_MEMORIA");
    char* puerto_memoria = config_get_string_value(config_scheduler, "PUERTO_MEMORIA");
    char* puerto_escucha = config_get_string_value(config_scheduler, "PUERTO_ESCUCHA");


    socket_memoria_global = crear_conexion(ip_memoria, puerto_memoria, logger_scheduler);
    int socket_memoria = socket_memoria_global;
    
    if (socket_memoria != -1) {
        log_info(logger_scheduler, "Conectado a Kernel Memory");
        enviar_handshake(socket_memoria, MODULO_KERNEL_SCHEDULER);
    }

    inicializar_planificadores();


    int socket_servidor = crear_servidor(puerto_escucha, logger_scheduler);
    if(socket_servidor != -1) {
        pthread_t hilo_conexiones;
        int* fd_serv = malloc(sizeof(int));
        *fd_serv = socket_servidor;
        pthread_create(&hilo_conexiones, NULL, hilo_atender_conexiones, fd_serv);
        pthread_detach(hilo_conexiones);
    }


    log_info(logger_scheduler, "Esperando a que se conecte una CPU");
    while(socket_cpu_global == -1) { usleep(100000); }
    sleep(1); // dar tiempo al hilo de la CPU

    log_info(logger_scheduler, "proceso de prueba para testear");
    t_proceso* p = crear_proceso(argv[2], 1, logger_scheduler);
    pthread_mutex_lock(&mutex_new);
    list_add(cola_new, p);
    pthread_mutex_unlock(&mutex_new);
    pthread_cond_signal(&cond_largo_plazo);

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
                 enviar_handshake_ok(socket_cliente);

                int id_cpu;
                recibir_datos(socket_cliente, &id_cpu, sizeof(int));

                t_cpu* cpu = crear_cpu(id_cpu, socket_cliente);
                pthread_mutex_lock(&mutex_cpus);
                list_add(lista_cpus, cpu);
                pthread_mutex_unlock(&mutex_cpus);

                log_info(logger_scheduler, "## CPU %d Conectada", id_cpu);
                pthread_cond_signal(&cond_corto_plazo); // por si había procesos esperando cpu

                int* fd_cliente = malloc(sizeof(int));
                *fd_cliente = socket_cliente;
                pthread_t hilo_cpu;
                pthread_create(&hilo_cpu, NULL, atender_conexion_cpu, fd_cliente);
                pthread_detach(hilo_cpu);
            }
            else if (modulo_conectado == HANDSHAKE_INTERRUPT) {
                 enviar_handshake_ok(socket_cliente);

                 int id_cpu;
                 recibir_datos(socket_cliente, &id_cpu, sizeof(int));

                 pthread_mutex_lock(&mutex_cpus);
                 t_cpu_scheduler* cpu = buscar_cpu_por_id(id_cpu);
                 if (cpu != NULL) {
                 cpu->socket_interrupt = socket_cliente;
                 log_info(logger_scheduler, "## Conexión de interrupciones registrada - CPU %d", id_cpu);
                 } else {
                 log_error(logger_scheduler, "## Llegó conexión de interrupt de CPU desconocida: %d", id_cpu);
                 }
                 pthread_mutex_unlock(&mutex_cpus);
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
