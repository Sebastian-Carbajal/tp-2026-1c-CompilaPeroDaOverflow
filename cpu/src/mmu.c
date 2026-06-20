#include "mmu.h"

uint32_t traducir_direccion(uint32_t dir_logica, uint32_t tam_max_segmento) {
    return dir_logica;
}

uint32_t obtener_num_segmento(uint32_t dir_logica, uint32_t tam_max_segmento) {
    return dir_logica / tam_max_segmento; 
}

uint32_t obtener_desplazamiento(uint32_t dir_logica, uint32_t tam_max_segmento) {
    return dir_logica % tam_max_segmento;
}

bool validar_acceso_segmento(uint32_t desplazamiento, uint32_t tamaño, uint32_t tam_max_segmento) {
    return (desplazamiento + tamaño) <= tam_max_segmento;
}

uint32_t obtener_direccion_fisica(uint32_t dir_logica, uint32_t tam_max_segmento) {
    // Falta tabla de segmentos
    return dir_logica;
}