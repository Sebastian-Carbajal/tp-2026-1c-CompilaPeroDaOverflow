#include "main.h"
#include <utils/utils.h>
#include <utils/conexion.h>
#include <utils/protocolo.h>

t_log* io_logger;
t_config* io_config;

char* ip;
char* puerto;
char* nivel_log;
int punto_conexion;


int main(int argc, char* argv[]) {
//  saludar("io");  
    if(argc < 3) {
        fprintf(stderr, "Error: Uso correcto: %s [config] [tipo]\n", argv[0]); // Validar argumentos ingresados en terminal
        return EXIT_FAILURE;
    }

    // Iniciar log y config IO
    io_config = crear_config(argv[1]);

    // Configurar datos de salida sobre Kernel
    ip = config_get_string_value(io_config, "IP_KERNEL");
    puerto = config_get_string_value(io_config, "PUERTO_KERNEL");
    nivel_log = config_get_string_value(io_config, "LOG_LEVEL");

    io_logger = iniciar_logger("io.log", "IO", nivel_log);

    // Se informa por consola la salida del nivel del log
    log_info(io_logger, "IP Kernel: %s", ip);
    log_info(io_logger, "Puerto Kernel: %s", puerto);
    log_info(io_logger, "LOG_LEVEL=%s", nivel_log);

    // Funcion crear_conexion con Kernel Schedule
    punto_conexion = crear_conexion(ip, puerto, io_logger); 
    
    if(punto_conexion == -1){
        log_info(io_logger, "Fallo al conectar con el Kernel Scheduler. Asegúrese de que esté iniciado en %s:%s", ip, puerto); 
    }
    else{
        // Socket connect exitoso y retorno del handshake enviado
        log_info(io_logger, "## Conectado a Kernel Scheduler");
        enviar_handshake(punto_conexion, MODULO_IO);
        log_info(io_logger, "Handshake enviado: %s", argv[2]);
    }

    close(punto_conexion);
    config_destroy(io_config);
    log_destroy(io_logger);

}

// Funcion original de handshake custom - no se usa mas pero se deja por referencia
void enviar_handshake_kernel(int punto_conexion, char* mensaje){
    uint32_t tamanio = strlen(mensaje) + 1;
    uint32_t codigo_operacion = 0; // Por ahora IO_HANDSHAKE = 0    

    send(punto_conexion, &codigo_operacion, sizeof(uint32_t), 0);
    send(punto_conexion, &tamanio, sizeof(uint32_t), 0);
    send(punto_conexion, mensaje, tamanio, 0);
}
