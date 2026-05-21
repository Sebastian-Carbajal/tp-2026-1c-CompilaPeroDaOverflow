#include "ciclo_de_instruccion.h"
#include <utils/serializacion.h>
#include <utils/protocolo.h>
#include "main.h"
#include "instrucciones.h"

static char* fetch(
    int socket_memoria,
    int pid,
    uint32_t pc
);

char* fetch(int socket_memoria, int pid, uint32_t pc) {

    log_info(logger, "## PID: %d - FETCH - Program Counter: %u", pid, pc);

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

void ciclo_instruccion(int socket_kernel, int socket_memoria, int pid, t_registros* registros) {

    while(1) {

        char* instruccion_raw =
            fetch(
                socket_memoria,
                pid,
                registros->PC++
            );

        t_instruccion* instruccion = decode(instruccion_raw);

        log_info(logger, "Instruccion: %s", instruccion->nombre);

        for(int i = 0; i < instruccion->cantidad_parametros; i++) {

            log_info(logger, "Parametro %d: %s", i, instruccion->parametros[i]);
        }

        destruir_instruccion(instruccion);

        free(instruccion_raw);
    }
}