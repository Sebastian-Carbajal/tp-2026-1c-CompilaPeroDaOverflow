#include <protocolo.h>
#include <serializacion.h>
#include <stdlib.h>


t_paquete* crear_paquete(t_op_code codigo) {

    t_paquete* paquete = malloc(sizeof(t_paquete));

    paquete->codigo_de_operacion = codigo;

    paquete->buffer = malloc(sizeof(t_buffer));

    paquete->buffer->tamaño = 0;
    paquete->buffer->stream = NULL;

    return paquete;
}


void agregar_a_paquete( t_paquete* paquete, void* valor, int size) {

    paquete->buffer->stream = realloc(
        paquete->buffer->stream,
        paquete->buffer->tamaño + size
    );

    memcpy(
        paquete->buffer->stream + paquete->buffer->tamaño,
        valor,
        size
    );

    paquete->buffer->tamaño += size;
}

void enviar_paquete(
    t_paquete* paquete,
    int socket_cliente
) {

    int bytes =
        sizeof(t_op_code)
        + sizeof(int)
        + paquete->buffer->tamaño;

    void* a_enviar = malloc(bytes);

    int offset = 0;

    memcpy(
        a_enviar + offset,
        &(paquete->codigo_de_operacion),
        sizeof(t_op_code)
    );

    offset += sizeof(t_op_code);

    memcpy(
        a_enviar + offset,
        &(paquete->buffer->tamaño),
        sizeof(int)
    );

    offset += sizeof(int);

    memcpy(
        a_enviar + offset,
        paquete->buffer->stream,
        paquete->buffer->tamaño
    );

    send(socket_cliente, a_enviar, bytes, 0);

    free(a_enviar);
}

void eliminar_paquete(t_paquete* paquete) {

    if(paquete == NULL) {
        return;
    }

    if(paquete->buffer != NULL) {

        free(paquete->buffer->stream);

        free(paquete->buffer);
    }

    free(paquete);
}

char* recibir_instruccion(
    int socket
) {

    t_op_code codigo =
        recibir_operacion(socket);

    if(codigo !=
        RESPUESTA_INSTRUCCION){
        return NULL;
    }

    int size;

    void* buffer =
        recibir_buffer(
            &size,
            socket
        );

    int offset = 0;

    int length;

    memcpy(
        &length,
        (char*)buffer + offset,
        sizeof(int)
    );

    offset += sizeof(int);

    char* instruccion =
        malloc(length);

    memcpy(
        instruccion,
        (char*)buffer + offset,
        length
    );

    free(buffer);

    return instruccion;
}