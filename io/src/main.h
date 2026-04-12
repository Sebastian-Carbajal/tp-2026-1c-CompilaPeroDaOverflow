#ifndef IO_H_
#define IO_H_

#define _POSIX_C_SOURCE 200112L
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <netdb.h>       // <--- netdb DEBE ir después de sys/socket.h
#include <commons/log.h>
#include <commons/config.h>
#include "main.h"


t_log* iniciar_io_logger(void);
t_config* iniciar_io_config(char*);
int crear_conexion(char* ip, char* puerto);
void enviar_handshake_kernel(int punto_conexion, char* mensaje);

extern t_log* io_logger;
extern t_config* io_config;
extern struct addrinfo *server_info;


extern char* ip;
extern char* puerto;


#endif