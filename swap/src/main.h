#ifndef SWAP_H_
#define SWAP_H_

#define _POSIX_C_SOURCE 200112L
#include <sys/mman.h> // Para mmap, PROT_READ, PROT_WRITE, MAP_SHARED
#include <fcntl.h>    // Para open, O_RDWR, O_CREAT
#include <unistd.h> 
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
#include <commons/bitarray.h>
#include <math.h>

extern t_log* swap_logger;
extern t_config* swap_config;

extern t_bitarray* bitmap_swap;
extern void* puntero_memoria_bitmap;
extern uint32_t cantidad_bloques_swap;

extern void* espacio_memoria_swap;

typedef struct {
    uint32_t tamanio_total; // SWAP_FILE
    uint32_t tamanio_bloque; // BLOCK_SIZE
} t_handshake_swap;

void preparar_espacio_swap(char* path, uint32_t tamanio, t_log* logger);
void enviar_handshake_swap(int punto_conexion, t_handshake_swap datos);
void inicializar_bitmap_swap(uint32_t tamanio_total, uint32_t tamanio_bloque);

#endif