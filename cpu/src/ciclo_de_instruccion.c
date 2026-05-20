#include "ciclo_de_instruccion.h"
#include <utils/serializacion.h>
#include <utils/protocolo.h>
#include "main.h"

static char* fetch(
    int socket_memoria,
    int pid,
    uint32_t pc
);

char* fetch(
    int socket_memoria,
    int pid,
    uint32_t pc
) {

    log_info(
        logger,
        "## PID: %d - FETCH - Program Counter: %u",
        pid,
        pc
    );

    t_paquete* paquete =
        crear_paquete(PETICION_INSTRUCCION);

    agregar_a_paquete(
        paquete,
        &pid,
        sizeof(int)
    );

    agregar_a_paquete(
        paquete,
        &pc,
        sizeof(uint32_t)
    );

    enviar_paquete(
        paquete,
        socket_memoria
    );

    eliminar_paquete(paquete);

    return recibir_instruccion(socket_memoria);
}