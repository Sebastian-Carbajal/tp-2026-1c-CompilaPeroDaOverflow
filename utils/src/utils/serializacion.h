#ifndef UTILS_SERIALIZACION_H_
#define UTILS_SERIALIZACION_H_

#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <utils/protocolo.h>
#include <utils/conexion.h>

t_paquete* crear_paquete(t_op_code codigo);
void agregar_a_paquete(t_paquete* paquete, void* valor, int size);
void enviar_paquete(t_paquete* paquete, int socket_cliente);
void eliminar_paquete(t_paquete* paquete);

t_op_code recibir_operacion(int socket);
void* recibir_buffer(int* size, int socket);

char* recibir_instruccion(int socket);
void enviar_instruccion(int socket, char* instruccion);
void enviar_respuesta_ok_paquete(int socket, t_op_code codigo);

#endif
