#include <utils/utils.h>
#include <utils/conexion.h>
#include <utils/protocolo.h>
#include <utils/serializacion.h>
#include "memory_stick_main.h"
#include "operaciones_memory_stick.h"

  t_config* config_memory_stick; 
  t_log* logger_memory_stick;

void *memoria = NULL;
int tamanio_stick = 0;
int memory_delay = 0;

int main(int argc, char* argv[]) {
  


  if(argc < Cantidad_Minima_Parametros){
    fprintf(stderr, "Error: Uso correcto: %s [Config] [Tamanio]\n", argv[0]);
    return EXIT_FAILURE;
  } // Valido que se ingresen correctamente los parametros
 
  config_memory_stick = crear_config(argv[1]);
  char *nivel_log = config_get_string_value(config_memory_stick, "LOG_LEVEL");
  logger_memory_stick = iniciar_logger("memory_stick.log", "memory_stick", nivel_log);

  char* ip_kernel_memory = config_get_string_value(config_memory_stick, "IP_MEMORIA");
  char* puerto_kernel_memory = config_get_string_value(config_memory_stick, "PUERTO_KERNEL_MEMORY");

  char* ip_local = config_get_string_value(config_memory_stick, "IP_MEMORY_STICK"); 
  char* puerto = config_get_string_value(config_memory_stick, "PUERTO_MEMORY_STICK");

  if(ip_local == NULL || puerto == NULL) {
      log_error(logger_memory_stick, "ERROR: Faltan 'IP_LOCAL' o 'PUERTO_MEMORY_STICK' en el config.");
      return EXIT_FAILURE;
  }

  tamanio_stick = atoi(argv[2]);
  memory_delay = config_get_int_value(config_memory_stick, "MEMORY_DELAY");
  memoria = malloc(tamanio_stick);
   if (memoria == NULL) {
        log_error(logger_memory_stick, "## Error al reservar memoria");
        log_destroy(logger_memory_stick);
      config_destroy(config_memory_stick);
      return EXIT_FAILURE;
  }



  int conexion_kernel_memory = crear_conexion(ip_kernel_memory, puerto_kernel_memory, logger_memory_stick);


    if(conexion_kernel_memory == -1){
      log_error(logger_memory_stick, "Fallo al conectar con el Kernel Memory. Asegúrese de que esté iniciado en %s:%s", ip_kernel_memory, puerto_kernel_memory);
      log_destroy(logger_memory_stick);
      config_destroy(config_memory_stick);
      free(memoria); 
    return EXIT_FAILURE;
  }
    else{
      if(enviar_handshake(conexion_kernel_memory, MODULO_MEMORY_STICK) == -1){
    log_error(logger_memory_stick, "Error en handshake con Kernel Memory");
    log_destroy(logger_memory_stick);
    config_destroy(config_memory_stick);
    free(memoria);
    close(conexion_kernel_memory);
    return EXIT_FAILURE;
}
      log_info(logger_memory_stick, "## Conectado a Kernel Memory");

      // Informar el tamaño de este Memory Stick al Kernel Memory.
      // El KM lo usa para ampliar el espacio total de memoria.
      uint32_t tam_a_enviar = (uint32_t) tamanio_stick;
      enviar_datos(conexion_kernel_memory, &tam_a_enviar, sizeof(uint32_t));

      int len_ip = strlen(ip_local) + 1;
      int len_puerto = strlen(puerto) + 1;

      enviar_datos(conexion_kernel_memory, &len_ip, sizeof(int));
      enviar_datos(conexion_kernel_memory, ip_local, len_ip);
      enviar_datos(conexion_kernel_memory, &len_puerto, sizeof(int));
      enviar_datos(conexion_kernel_memory, puerto, len_puerto);
      
      log_info(logger_memory_stick, "## DEBUG: info enviada al KM (IP: %s, Puerto: %s)", ip_local, puerto);

      log_info(logger_memory_stick, "## DEBUG: tamano enviado al KM");

      int *fd_kernel_memory = malloc(sizeof(int));
        *fd_kernel_memory= conexion_kernel_memory;
        
        pthread_t hilo_kernel_memory;
        pthread_create(&hilo_kernel_memory, NULL, atender_kernel_memory, fd_kernel_memory);
        pthread_detach(hilo_kernel_memory);
      
    }


  log_info(logger_memory_stick, "## Creando servidor en puerto %s", puerto);

  int servidor_CPUs = crear_servidor(puerto, logger_memory_stick);
  if(servidor_CPUs == -1){
    log_error(logger_memory_stick, "Error al crear servidor");
    log_destroy(logger_memory_stick);
    config_destroy(config_memory_stick);
    free(memoria);
    close(conexion_kernel_memory);
    return EXIT_FAILURE;
}
  log_info(logger_memory_stick, "## Servidor creado: %d", servidor_CPUs);


  while(1){
    //Espero a que se conecte una CPU
    int socket_cliente = esperar_cliente(servidor_CPUs, logger_memory_stick);

    //Caso de error al aceptar la conexion de una CPU
    if(socket_cliente == -1){
      log_error(logger_memory_stick, "Error al aceptar la conexion de una CPU");
      continue;
  }

  //Cuando se conecta una CPU, guardo su fd en malloc, para que no se pisen los fd de las otras CPUs que se puedan conectar
     int *fd_cliente = malloc(sizeof(int));
     *fd_cliente = socket_cliente;

  //Creo un hilo para atender a cada CPU que se conecte
    pthread_t hilo;
    pthread_create(&hilo, NULL, atender_cliente, fd_cliente);
    pthread_detach(hilo);
}

    //Libero todo
    free(memoria);
    close(servidor_CPUs);
    close(conexion_kernel_memory);
    log_destroy(logger_memory_stick);
    config_destroy(config_memory_stick);
    return 0;
}


//LIBERAR TODO BIEN
//CHECKEAR LIBERACION DE MEMO DEL HILO