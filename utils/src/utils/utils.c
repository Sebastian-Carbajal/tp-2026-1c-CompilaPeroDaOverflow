#include <utils/utils.h>

void saludar(char* quien) {
    printf("Hola desde %s!!\n", quien);
}

t_log* iniciar_logger(char* archivo_log, char* nombre_modulo, char* nivel_str){
    t_log_level nivel = log_level_from_string(nivel_str);
    t_log* nuevo_logger = log_create(archivo_log, nombre_modulo, true, nivel);
    if (nuevo_logger == NULL) {
        perror("Error al crear el logger");
        exit(EXIT_FAILURE);
    }
    return nuevo_logger;
}

t_config* crear_config(char* path){
    t_config* nuevo_config;
    nuevo_config = config_create(path);
    if(nuevo_config == NULL) {
        perror("Error al cargar el archivo de configuracion");
        exit(EXIT_FAILURE);
    }
    return nuevo_config;
}

// crear_conexion, iniciar_servidor, esperar_cliente y enviar_handshake
// se eliminaron de aca porque ahora estan en conexion.c
