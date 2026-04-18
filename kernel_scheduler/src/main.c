#include <stdlib.h>
#include <stdio.h>
#include <commons/log.h>
#include <commons/config.h>
#include <utils/utils.h>
#include <utils/conexion.h>
#include "main.h"

t_log* logger_scheduler;
t_config* config_scheduler;

int main(int argc, char* argv[]) {
    logger_scheduler = iniciar_logger("kernel_scheduler.log", "SCHEDULER", "INFO");
    config_scheduler = crear_config("kernel_scheduler.config");

    char* ip_memoria = config_get_string_value(config_scheduler, "IP_MEMORIA");
    char* puerto_memoria = config_get_string_value(config_scheduler, "PUERTO_MEMORIA");
    char* puerto_escucha = config_get_string_value(config_scheduler, "PUERTO_ESCUCHA");

    int socket_memoria = crear_conexion(ip_memoria, puerto_memoria, logger_scheduler);
    
    if (socket_memoria != -1) {
        log_info(logger_scheduler, "Conectado a Kernel Memory");
        enviar_handshake(socket_memoria, MODULO_KERNEL_SCHEDULER);
    } 

    int socket_servidor = crear_servidor(puerto_escucha, logger_scheduler);
    
    if (socket_servidor != -1) {
        log_info(logger_scheduler, "Esperando conexiones de CPUs o IO");
    
        int socket_cliente = esperar_cliente(socket_servidor, logger_scheduler);
        
        if (socket_cliente != -1) {
            t_tipo_modulo modulo_conectado = recibir_handshake(socket_cliente);
            if (modulo_conectado == MODULO_CPU) {
                log_info(logger_scheduler, "CPU Conectada");
                enviar_handshake_ok(socket_cliente);
            }
        }
    }

    config_destroy(config_scheduler);
    log_destroy(logger_scheduler);

    return EXIT_SUCCESS;
}
