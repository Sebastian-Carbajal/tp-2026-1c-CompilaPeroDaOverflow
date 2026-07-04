#include "ciclo_de_instruccion.h"
#include "main.h"
#include "instrucciones.h"
#include "fetch.h"
#include "execute.h"
#include "decode.h"
#include "mmu.h"
#include "check_interrupt.h" 

#include <stdbool.h>
#include <string.h>
#include <stdlib.h>

void ciclo_instruccion(int socket_kernel, int socket_memoria, int socket_memory_stick, int pid,int id_cpu, t_registros* registros, uint32_t tam_max_segmento, t_list* tabla_segmentos) {

    bool continua_ciclo_de_instruccion = true;

    while(continua_ciclo_de_instruccion) {

        if (hay_interrupcion && pid_interrumpido == pid) {

            log_info(logger, "## Interrupción recibida");

            hay_interrupcion = false;

            break;
        }

        uint32_t pc_antiguo = registros->PC;

        char* instruccion_raw = fetch(socket_memoria, pid, registros->PC);

        t_instruccion* instruccion = decode(instruccion_raw);

        char parametros[MAX_LOG_PARAMS] = "";

        for(int i = 0; i < instruccion->cantidad_parametros; i++) {

            strncat(parametros, instruccion->parametros[i], MAX_LOG_PARAMS - strlen(parametros) - 1);
    
            if(i != instruccion->cantidad_parametros - 1){

                strncat(parametros, " ", MAX_LOG_PARAMS - strlen(parametros) - 1);
            }
        }

        log_info(logger, "## PID: %d - Ejecutando: %s - %s", pid, instruccion->nombre, parametros);

       continua_ciclo_de_instruccion = execute(instruccion, registros, socket_kernel, 
                                            socket_memoria, socket_memory_stick, pid, id_cpu, tam_max_segmento, tabla_segmentos);

        if(registros->PC == pc_antiguo){
            registros->PC++;
        }

        destruir_instruccion(instruccion);

        free(instruccion_raw);
    }
}