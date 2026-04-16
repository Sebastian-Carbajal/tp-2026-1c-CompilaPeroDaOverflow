#ifndef UTILS_CONEXION_H_
#define UTILS_CONEXION_H_

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/socket.h>
#include <netdb.h>
#include <arpa/inet.h>
#include <commons/log.h>
#include <utils/protocolo.h>

int crear_servidor(char* puerto, t_log* logger);
int esperar_cliente(int socket_servidor, t_log* logger);
int crear_conexion(char* ip, char* puerto, t_log* logger);

int enviar_handshake(int socket, t_tipo_modulo tipo_modulo);
t_tipo_modulo recibir_handshake(int socket);
void enviar_handshake_ok(int socket);

int enviar_datos(int socket, void* datos, int tamanio);
int recibir_datos(int socket, void* buffer, int tamanio);

#endif
