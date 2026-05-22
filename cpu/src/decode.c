#include "decode.h"
#include <stdlib.h>
#include <string.h>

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