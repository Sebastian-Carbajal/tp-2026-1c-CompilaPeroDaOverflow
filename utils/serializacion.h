#ifndef SERIALIZACION_H_
#define SERIALIZACION_H_

#include "protocolo.h"

t_paquete* crear_paquete(t_op_code codigo);

void agregar_a_paquete(
    t_paquete* paquete,
    void* valor,
    int size
);

void enviar_paquete(
    t_paquete* paquete,
    int socket
);

void* recibir_buffer(
    int* size,
    int socket
);

t_op_code recibir_operacion(
    int socket
);

void eliminar_paquete(
    t_paquete* paquete
);

#endif