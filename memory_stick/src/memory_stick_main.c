#include <utils/utils.h>
#include <utils/conexion.h>
#include <utils/protocolo.h>
#include "memory_stick_main.h"


int main(int argc, char* argv[]) {
  
  t_log* logger_memory_stick = log_create("memory_stick.log", "memory_stick", true, LOG_LEVEL_INFO);
  t_config* config_memory_stick = crear_config(argv[1]);

  char* ip_kernel_memory = config_get_string_value(config_memory_stick, "IP_KERNEL_MEMORY");
  char* puerto_kernel_memory = config_get_string_value(config_memory_stick, "PUERTO_KERNEL_MEMORY");

  if(argc < Cantidad_Minima_Parametros){
    fprintf(stderr, "Error: Uso correcto: %s [Config] [Tamanio]\n", argv[0]);
    return EXIT_FAILURE;
  } // Valido que se ingresen correctamente los parametros

  int conexion_kernel_memory = crear_conexion(ip_kernel_memory, puerto_kernel_memory, logger_memory_stick);
    if(conexion_kernel_memory == -1){
      log_info(logger_memory_stick, "Fallo al conectar con el Kernel Memory. Asegúrese de que esté iniciado en %s:%s", ip_kernel_memory, puerto_kernel_memory);
    }
    else{
      enviar_handshake(conexion_kernel_memory, MODULO_MEMORY_STICK);
      log_info(logger_memory_stick, "## Conectado a Kernel Memory");
    }

  //Por ahora sigue siendo una conexion con UNA SOLA CPU, siendo el stick el servidor
  char* puerto = config_get_string_value(config_memory_stick, "PUERTO_MEMORY_STICK");

  //int servidor_CPUs = iniciar_servidor(puerto, logger_memory_stick); ???

    
    log_destroy(logger_memory_stick);
    config_destroy(config_memory_stick);
    return 0;
}
