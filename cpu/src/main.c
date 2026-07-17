#include "main.h"
#include <stdio.h>
#include <registros.h>
#include <contexto.h>
#include <instrucciones.h>
#include <ciclo_de_instruccion.h>
#include <check_interrupt.h>
#include <utils/utils.h>
#include <utils/conexion.h>
#include <utils/protocolo.h>
#include <bits/pthreadtypes.h>


t_log* logger;
t_config* config;


int recibir_pid(int socket) {
    int pid;
    recibir_datos(socket, &pid, sizeof(int));
    return pid;
}

int main(int argc, char* argv[]) {
    
    if(argc < cant_minima_de_parametros_CPU){
        
        printf("Uso: ./cpu [config] [id]\n");

        return EXIT_FAILURE;
    }

    char* path_config = argv[1];
    char* id_cpu  = argv[2];
    int id_cpu_int = atoi(id_cpu);

    config = crear_config(path_config);
    char* log_level = config_get_string_value(config, "LOG_LEVEL");
    logger = iniciar_logger("cpu.log", id_cpu, log_level);

    char* ip_kernel = config_get_string_value(config, "IP_KERNEL");
    char* puerto_kernel = config_get_string_value(config, "PUERTO_KERNEL");
    
    char* ip_kernel_memoria = config_get_string_value(config, "IP_MEMORIA");
    char* puerto_kernel_memoria = config_get_string_value(config, "PUERTO_KERNEL_MEMORIA");

    char* ip_memory_stick = config_get_string_value(config, "IP_MEMORY_STICK");
    char* puerto_memory_stick = config_get_string_value(config, "PUERTO_MEMORY_STICK");

    char* tam_segmento_str = config_get_string_value(config, "TAM_MAX_SEGMENTO");
    uint32_t tam_max_segmento = (uint32_t) atoi(tam_segmento_str);
   

    int conexion_kernel = crear_conexion(ip_kernel, puerto_kernel, logger);
    int conexion_kernel_memoria = crear_conexion(ip_kernel_memoria, puerto_kernel_memoria, logger);
    int conexion_memory_stick = crear_conexion(ip_memory_stick, puerto_memory_stick, logger);
    
    if (conexion_kernel == -1 || conexion_kernel_memoria == -1 ){
        log_error(logger, error_de_conexion);

        return EXIT_FAILURE;
    }

    enviar_handshake(conexion_kernel, MODULO_CPU);
    enviar_datos(conexion_kernel, &id_cpu_int, sizeof(int));

    enviar_handshake(conexion_kernel_memoria, MODULO_CPU);
    enviar_datos(conexion_kernel_memoria, &id_cpu_int, sizeof(int));

    enviar_handshake(conexion_memory_stick, MODULO_CPU);
    enviar_datos(conexion_memory_stick, &id_cpu_int, sizeof(int));


    pthread_t hilo_interrupt;
    int conexion_interrupt = crear_conexion(ip_kernel, puerto_kernel, logger);
    enviar_handshake(conexion_interrupt, HANDSHAKE_INTERRUPT); 
    enviar_datos(conexion_interrupt, &id_cpu_int, sizeof(int));
    pthread_create(&hilo_interrupt, NULL, atender_interrupt, &conexion_interrupt);
    

    log_info(logger, "CPU %s conectada correctamente", id_cpu);

    
    t_registros registros;

    inicializar_registros(&registros);

    while(1){

        int pid;
        int bytes = recv(conexion_kernel, &pid, sizeof(int), MSG_WAITALL);

        if (bytes <= 0) {
            log_warning(logger, "## Se perdió la conexión con el Scheduler (Dispatch). Apagando CPU...");
            break; // SALIMOS DEL BUCLE INFINITO
        }

        t_contexto_ejecucion contexto =
            solicitar_contexto( conexion_kernel_memoria, pid);

        ciclo_instruccion(
             conexion_kernel,
             conexion_kernel_memoria,
             conexion_memory_stick,
             pid,
             id_cpu_int,
             &contexto.registros,
             tam_max_segmento,
             contexto.tabla_segmentos
         );

         list_destroy_and_destroy_elements(contexto.tabla_segmentos, free);
    }

    pthread_join(hilo_interrupt, NULL);

    config_destroy(config);

	log_destroy(logger);

    close(conexion_kernel);
    close(conexion_kernel_memoria);
    close(conexion_memory_stick);


    return 0;
}
