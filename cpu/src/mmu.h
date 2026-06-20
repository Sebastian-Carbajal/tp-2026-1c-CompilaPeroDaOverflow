#ifndef MMU_H
#define MMU_H

#include <stdint.h>
#include <stdbool.h>
#include <commons/collections/list.h>

typedef struct {
    int id;
    uint32_t base;
    uint32_t tamanio;
} t_segmento;

typedef struct {
    uint32_t num_segmento;
    uint32_t desplazamiento;
} t_direccion_logica;

int traducir_direccion(t_list* tabla_segmentos, uint32_t dir_logica, uint32_t tamanio, uint32_t* dir_fisica, uint32_t tam_max_segmento);

uint32_t obtener_num_segmento(uint32_t dir_logica, uint32_t tam_max_segmento);

uint32_t obtener_desplazamiento(uint32_t dir_logica, uint32_t tam_max_segmento);

bool validar_acceso_segmento(uint32_t desplazamiento, uint32_t tamaño, uint32_t tam_max_segmento);

t_segmento* buscar_segmento(t_list* tabla_segmentos, int id);

#endif