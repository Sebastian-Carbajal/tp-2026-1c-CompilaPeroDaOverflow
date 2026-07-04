#include "contexto.h"
#include "registros.h"
#include "mmu.h"
#include <utils/protocolo.h>
#include <utils/serializacion.h>

t_contexto_ejecucion solicitar_contexto(int socket_memoria, int pid){
    
    t_contexto_ejecucion contexto = {0};
    contexto.pid = pid;
    
    t_paquete* paquete = crear_paquete(PEDIR_CONTEXTO);
    agregar_a_paquete(paquete, &pid, sizeof(int));
    enviar_paquete(paquete, socket_memoria);
    eliminar_paquete(paquete);
    
    int tamaño_recibido;
    void* buffer = recibir_buffer(&tamaño_recibido, socket_memoria);
    
    int offset = 0;
    memcpy(&contexto.registros, (char*)buffer + offset, sizeof(t_registros));
    offset += sizeof(t_registros);
    
    int cantidad_segmentos;
    memcpy(&cantidad_segmentos, (char*)buffer + offset, sizeof(int));
    offset += sizeof(int);
    
    contexto.tabla_segmentos = list_create();
    for (int i = 0; i < cantidad_segmentos; i++) {
        t_segmento* seg = malloc(sizeof(t_segmento));
        memcpy(seg, (char*)buffer + offset, sizeof(t_segmento));
        offset += sizeof(t_segmento);
        list_add(contexto.tabla_segmentos, seg);
    }
    
    free(buffer);
    
    return contexto;
}

void actualizar_contexto(
    int socket_memoria,
    t_contexto_ejecucion* contexto
);

//TODO