#include "ciclo_de_instruccion.h"
#include "main.h"
#include "instrucciones.h"
#include "fetch.h"
#include "execute.h"



void ciclo_instruccion(int socket_kernel, int socket_memoria, int pid, t_registros* registros) {

    while(1) {

        uint32_t pc_antiguo = registros->PC;

        char* instruccion_raw = fetch(socket_memoria, pid, registros->PC++);

        t_instruccion* instruccion = decode(instruccion_raw);

        log_info(logger, "## PID: %d - Ejecutando: %s", pid, instruccion->nombre);

        execute(instruccion, registros);

        if(registros->PC == pc_antiguo){
            registros->PC++;
        }

        destruir_instruccion(instruccion);

        free(instruccion_raw);
    }
}