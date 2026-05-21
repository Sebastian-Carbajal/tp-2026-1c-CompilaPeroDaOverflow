#include "instrucciones.h"
#include <stdlib.h>
#include <string.h>

void incializar_CPU(){

    t_contexto_ejecucion contexto;

    contexto.pid = recibir_pid(conexion_kernel);

    inicializar_registros(&contexto.registros);

    ciclo_instruccion(
        conexion_kernel,
        conexion_kernel_memoria,
        contexto.pid,
        &contexto.registros
    );
}

t_instruccion* decode(char* instruccion_raw) {

    t_instruccion* instruccion = malloc(sizeof(t_instruccion));

    instruccion->cantidad_parametros = 0;

    char* copia = strdup(instruccion_raw);

    char* token = strtok(copia, " ");

    instruccion->nombre = strdup(token);

    while(token != NULL && instruccion->cantidad_parametros < MAX_PARAMETROS) {

        instruccion->parametros[instruccion->cantidad_parametros] = strdup(token);

        instruccion->cantidad_parametros++;
    }

    free(copia);

    return instruccion;
}

void destruir_instruccion(t_instruccion* instruccion) {

    if(instruccion == NULL) {
        return;
    }

    free(instruccion->nombre);

    for(int i = 0; i < instruccion->cantidad_parametros; i++) {

        free(instruccion->parametros[i]);
    }

    free(instruccion);
}