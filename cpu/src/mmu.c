#include "mmu.h"
#include <stddef.h>

t_segmento* buscar_segmento(t_list* tabla_segmentos, int id) {
    for (int i = 0; i < list_size(tabla_segmentos); i++) {
        t_segmento* seg = list_get(tabla_segmentos, i);
        if (seg->id == id) return seg;
    }
    return NULL;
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


int traducir_direccion(t_list* tabla_segmentos, uint32_t dir_logica, uint32_t tamanio, uint32_t* dir_fisica, uint32_t tam_max_segmento) {
    
    int num_segmento = obtener_num_segmento(dir_logica, tam_max_segmento);
    uint32_t desplazamiento = obtener_desplazamiento(dir_logica, tam_max_segmento);
    
    t_segmento* seg = buscar_segmento(tabla_segmentos, num_segmento);
    if (seg == NULL) return -1;  
    
    if (desplazamiento + tamanio > seg->tamanio) return -1;
    

    *dir_fisica = seg->base + desplazamiento;
    
    return 0;  
}