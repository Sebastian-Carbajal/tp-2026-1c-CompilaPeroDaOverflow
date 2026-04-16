#include <utils/utils.h>
#include "main.h"

int main(int argc, char* argv[]) {
    
    if(argc < cant_minima_de_parametros_CPU){
        
        printf("Uso: ./cpu [config] [id]\n");

        return EXIT_FAILURE;
    }

    char* path_config = argv[1];
    char* id_cpu  = argv[2];

    t_config* config = crear_config(path_config);
    char* log_level = config_get_string_value(config, "LOG_LEVEL");
    t_log* logger = iniciar_logger("cpu.log", id_cpu, log_level);

    char* ip_kernel = config_get_string_value(config, "IP_KERNEL");
    char* puerto_kernel = config_get_string_value(config, "PUERTO_KERNEL");
    char* ip_kernel_memoria = config_get_string_value(config, "IP_KERNEL_MEMORIA");
    char* puerto_kernel_memoria = config_get_string_value(config, "PUERTO_KERNEL_MEMORIA");

    int conexion_kernel = crear_conexion(ip_kernel, puerto_kernel);
    int conexion_kernel_memoria = crear_conexion(ip_kernel_memoria, puerto_kernel_memoria);

    if (conexion_kernel == -1 || conexion_kernel_memoria == -1){
        log_error(logger, error_de_conexion);

        return EXIT_FAILURE;
    }

    log_info(logger, "CPU %s conectada correctamente", id_cpu);





    return 0;
}
