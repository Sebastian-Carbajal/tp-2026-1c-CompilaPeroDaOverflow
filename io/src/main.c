#include "main.h"

t_log* io_logger;
t_config* io_config;
char* ip;
char* puerto;
int punto_conexion;


int main(int argc, char* argv[]) {
//  saludar("io");  
    if(argc < 3) {
        fprintf(stderr, "Error: Uso correcto: %s [config] [tipo]\n", argv[0]); // Validar argumentos ingresados en terminal
        return EXIT_FAILURE;
    }

    io_logger = iniciar_io_logger();
    io_config = iniciar_io_config(argv[1]);

    if(io_config == NULL) {
        log_error(io_logger, "No se pudo cargar el archivo de configuracion %s", argv[1]); // Validar io_config
        return EXIT_FAILURE;
    }

    ip = config_get_string_value(io_config, "IP_KERNEL");
    puerto = config_get_string_value(io_config, "PUERTO_KERNEL");

    log_info(io_logger, "IP Kernel: %s", ip);
    log_info(io_logger, "Puerto Kernel: %s", puerto);

    // Funcion crear_conexion
    punto_conexion = crear_conexion(ip, puerto);
    if (punto_conexion != -1) { // Validar resultado de socket connect()
        log_info(io_logger, "Conectado a Kernel Scheduler");
        enviar_handshake_kernel(punto_conexion, argv[2]);
        log_info(io_logger, "Handshake enviado: %s", argv[2]);
    } else {
        log_error(io_logger, "Fallo al conectar con el Kernel Scheduler"); // Manejo de salida con error

    }

    config_destroy(io_config);
    log_destroy(io_logger);

}


t_log* iniciar_io_logger(){
    t_log* new_log;
    new_log = log_create("io.log", "io", true, LOG_LEVEL_INFO);
    return new_log;
}

t_config* iniciar_io_config(char* path){
    t_config* new_config;
    new_config = config_create(path);
    return new_config;
}

int crear_conexion(char* ip, char* puerto){ 
    struct addrinfo hints;
    struct addrinfo *server_info;

    memset(&hints, 0, sizeof(hints));
    hints.ai_family = AF_INET;
	hints.ai_socktype = SOCK_STREAM;

    int err = getaddrinfo(ip, puerto, &hints, &server_info);
    
    int io_conexion = socket(server_info->ai_family, server_info->ai_socktype, server_info->ai_protocol);

    if (err == -1) {
        log_error(io_logger, "No se pudo conectar con el Kernel");
        freeaddrinfo(server_info);
        close(io_conexion); // Si el socket se creó pero no conectó, hay que cerrarlo
        return -1; 
    }

    err = connect(io_conexion, server_info->ai_addr, server_info->ai_addrlen);

    freeaddrinfo(server_info);

    return io_conexion;
}


void enviar_handshake_kernel(int punto_conexion, char* mensaje){
    uint32_t tamanio = strlen(mensaje) + 1;
    uint32_t codigo_operacion = 0; // Por ahora IO_HANDSHAKE = 0    

    send(punto_conexion, &codigo_operacion, sizeof(uint32_t), 0);
    send(punto_conexion, &tamanio, sizeof(uint32_t), 0);
    send(punto_conexion, &mensaje, tamanio, 0);
}
