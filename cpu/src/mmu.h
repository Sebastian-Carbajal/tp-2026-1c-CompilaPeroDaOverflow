#ifndef MMU_H
#define MMU_H

#include <stdint.h>
#include <stdbool.h>

typedef struct {
    uint32_t num_segmento;
    uint32_t desplazamiento;
} t_direccion_logica;

uint32_t traducir_direccion(uint32_t dir_logica, uint32_t tam_max_segmento);

uint32_t obtener_num_segmento(uint32_t dir_logica, uint32_t tam_max_segmento);

uint32_t obtener_desplazamiento(uint32_t dir_logica, uint32_t tam_max_segmento);

bool validar_acceso_segmento(uint32_t desplazamiento, uint32_t tamaño, uint32_t tam_max_segmento);

uint32_t obtener_direccion_fisica(uint32_t dir_logica, uint32_t tam_max_segmento);

#endif