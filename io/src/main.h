#ifndef IO_H_
#define IO_H_

#define _POSIX_C_SOURCE 200112L
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <netdb.h>
#include <commons/log.h>
#include <commons/config.h>

void enviar_handshake_kernel(int punto_conexion, char* mensaje);

extern t_log* io_logger;
extern t_config* io_config;

extern char* ip;
extern char* puerto;
extern char* nivel_log;

extern char* ip_memory;
extern char* port_memory;

#endif