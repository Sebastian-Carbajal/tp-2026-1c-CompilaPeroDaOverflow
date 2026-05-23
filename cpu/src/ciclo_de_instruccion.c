#include "ciclo_de_instruccion.h"
#include "main.h"
#include "instrucciones.h"
#include "fetch.h"
#include "execute.h"
#include "decode.h"

#include <stdbool.h>
#include <string.h>
#include <stdlib.h>



void ciclo_instruccion(int socket_kernel, int socket_memoria, int pid, t_registros* registros) {

    bool continua_ciclo_de_instruccion = true;

    while(continua_ciclo_de_instruccion) {

        uint32_t pc_antiguo = registros->PC;

        char* instruccion_raw = fetch(socket_memoria, pid, registros->PC);

        t_instruccion* instruccion = decode(instruccion_raw);

        char parametros[MAX_LOG_PARAMS] = "";

        for(int i = 0; i < instruccion->cantidad_parametros; i++) {

            strcat(parametros, instruccion->parametros[i]);

            if(i != instruccion->cantidad_parametros - 1){
                strcat(parametros, " ");
            }
        }

        log_info(logger, "## PID: %d - Ejecutando: %s - %s", pid, instruccion->nombre, parametros);

        continua_ciclo_de_instruccion = execute(instruccion, registros, socket_kernel, pid);

        if(registros->PC == pc_antiguo){
            registros->PC++;
        }

        destruir_instruccion(instruccion);

        free(instruccion_raw);
    }
}