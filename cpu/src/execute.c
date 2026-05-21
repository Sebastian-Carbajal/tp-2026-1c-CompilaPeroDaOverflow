#include "execute.h"
#include <string.h>
#include <stdlib.h>


void execute(t_instruccion* instruccion, t_registros* registros) {

    if(strcmp(instruccion->nombre, "NOOP") == 0)
        return;

    if(strcmp(instruccion->nombre, "SET") == 0) {

        t_registro_ref reg =
            obtener_registro(
                registros,
                instruccion->parametros[0]
            );

        uint32_t valor =
            atoi(instruccion->parametros[1]);

        escribir_registro(reg, valor);

        return;
    }

    if(strcmp(instruccion->nombre, "SUM") == 0) {

        t_registro_ref destino =
            obtener_registro(
                registros,
                instruccion->parametros[0]
            );

        t_registro_ref origen =
            obtener_registro(
                registros,
                instruccion->parametros[1]
            );

        uint32_t resultado =
            leer_registro(destino)
            + leer_registro(origen);

        escribir_registro(
            destino,
            resultado
        );

        return;
    }

    if(strcmp(instruccion->nombre, "SUB") == 0) {

        t_registro_ref destino =
            obtener_registro(
                registros,
                instruccion->parametros[0]
            );

        t_registro_ref origen =
            obtener_registro(
                registros,
                instruccion->parametros[1]
            );

        uint32_t resultado =
            leer_registro(destino)
            - leer_registro(origen);

        escribir_registro(
            destino,
            resultado
        );

        return;
    }

    if(strcmp(instruccion->nombre, "JNZ") == 0) {

        t_registro_ref reg =
            obtener_registro(
                registros,
                instruccion->parametros[0]
            );

        if(leer_registro(reg) != 0) {

            registros->PC =
                atoi(
                    instruccion->parametros[1]
                );
        }
    }
}

static uint32_t leer_registro(t_registro_ref registro) {

    if(registro.tipo == REG_8)
        return *(uint8_t*) registro.direccion;

    return *(uint32_t*) registro.direccion;
}

static void escribir_registro(t_registro_ref registro, uint32_t valor) {

    if(registro.tipo == REG_8) {

        *(uint8_t*) registro.direccion =
            (uint8_t) valor;

        return;
    }

    *(uint32_t*) registro.direccion =
        valor;
}