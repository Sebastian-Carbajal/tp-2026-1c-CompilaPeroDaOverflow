#ifndef UTILS_UTILS_H_
#define UTILS_UTILS_H_

#define _POSIX_C_SOURCE 200112L // Previene el struct addrinfo incompleto 
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <unistd.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <netdb.h>
#include <pthread.h>
#include <commons/log.h>
#include <commons/config.h>

/**
* @brief Imprime un saludo por consola
* @param quien Módulo desde donde se llama a la función
* @return No devuelve nada
*/   

void saludar(char* quien);
t_log* iniciar_logger(char* archivo_log, char* nombre_modulo, char* nivel_str);
t_config* crear_config(char* path);

// crear_conexion, iniciar_servidor, esperar_cliente y enviar_handshake
// se eliminaron de aca porque ahora estan en conexion.h / conexion.c

#endif
