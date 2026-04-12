#ifndef SWAP_H_
#define SWAP_H_

#define _POSIX_C_SOURCE 200112L
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <netdb.h>
#include <commons/log.h>
#include <commons/config.h>

extern t_log* swap_logger;
extern t_config* swap_config;

typedef struct {
    uint32_t tamanio_total; // SWAP_FILE
    uint32_t tamanio_bloque; // BLOCK_SIZE
} t_handshake_swap;

void preparar_espacio_swap(char* path, uint32_t tamanio, t_log* logger);
void enviar_handshake_swap(int punto_conexion, t_handshake_swap datos);

#endif