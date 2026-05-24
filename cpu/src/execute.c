#include "execute.h"
#include <string.h>
#include <stdlib.h>
#include "main.h"

static uint32_t leer_registro(t_registro_ref registro);
static void escribir_registro(t_registro_ref registro, uint32_t valor);
static bool es_syscall(char* nombre);


bool execute(t_instruccion* instruccion, t_registros* registros,  int socket_kernel, int pid) {

    switch(instruccion->tipo) {
    
        case INST_NOOP:
            return true;
            

        case INST_SET:

            t_registro_ref reg =
                obtener_registro(
                    registros,
                    instruccion->parametros[0]
                );

            uint32_t valor =
                atoi(instruccion->parametros[1]);

            escribir_registro(reg, valor);

            return true;


        case INST_SUM:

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
                leer_registro(destino) + leer_registro(origen);

            escribir_registro(destino, resultado);

            return true;


        case INST_SUB:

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
                leer_registro(destino) - leer_registro(origen);

            escribir_registro(destino, resultado);

            return true;


        case INST_JNZ:

            t_registro_ref reg =
                obtener_registro(
                    registros,
                    instruccion->parametros[0]
                );

            if(leer_registro(reg) != 0) {

                registros->PC =
                    atoi(instruccion->parametros[1]);
            }

            return true;


        case INST_EXIT:

            log_info(logger, "## PID: %d - EXIT", pid);

            return false;


        case INST_SLEEP:
        case INST_STDIN:
        case INST_STDOUT:
        case INST_MUTEX_CREATE:
        case INST_MUTEX_LOCK:
        case INST_MUTEX_UNLOCK:
        case INST_INIT_PROC:

            log_info(logger, "## PID: %d - Syscall: %s", pid, instruccion->nombre);

            return false;


        case INST_DESCONOCIDA:

            log_error(logger, "Instruccion desconocida: %s", instruccion->nombre);

            return false;
    }

    return false;
}


static uint32_t leer_registro(t_registro_ref registro) {

    if(registro.tipo == REG_8)
        return *(uint8_t*) registro.ptr;

    return *(uint32_t*) registro.ptr;
}

static void escribir_registro(t_registro_ref registro, uint32_t valor) {

    if(registro.tipo == REG_8) {

        *(uint8_t*) registro.ptr = (uint8_t) valor;

        return;
    }

    *(uint32_t*) registro.ptr = valor;
}

static bool es_syscall(char* nombre) {

    return strcmp(nombre, "SLEEP") == 0
        || strcmp(nombre, "STDIN") == 0
        || strcmp(nombre, "STDOUT") == 0
        || strcmp(nombre, "MUTEX_CREATE") == 0
        || strcmp(nombre, "MUTEX_LOCK") == 0
        || strcmp(nombre, "MUTEX_UNLOCK") == 0
        || strcmp(nombre, "INIT_PROC") == 0
        || strcmp(nombre, "EXIT") == 0;
}