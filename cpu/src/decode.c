#include "decode.h"
#include <string.h>
#include <stdlib.h>

static t_tipo_instruccion obtener_tipo_instruccion(const char* nombre) {

    if(strcmp(nombre, "NOOP") == 0)
        return INST_NOOP;

    if(strcmp(nombre, "SET") == 0)
        return INST_SET;

    if(strcmp(nombre, "SUM") == 0)
        return INST_SUM;

    if(strcmp(nombre, "SUB") == 0)
        return INST_SUB;

    if(strcmp(nombre, "JNZ") == 0)
        return INST_JNZ;

    if(strcmp(nombre, "SLEEP") == 0)
        return INST_SLEEP;

    if(strcmp(nombre, "STDIN") == 0)
        return INST_STDIN;

    if(strcmp(nombre, "STDOUT") == 0)
        return INST_STDOUT;

    if(strcmp(nombre, "MUTEX_CREATE") == 0)
        return INST_MUTEX_CREATE;

    if(strcmp(nombre, "MUTEX_LOCK") == 0)
        return INST_MUTEX_LOCK;

    if(strcmp(nombre, "MUTEX_UNLOCK") == 0)
        return INST_MUTEX_UNLOCK;

    if(strcmp(nombre, "INIT_PROC") == 0)
        return INST_INIT_PROC;

    if(strcmp(nombre, "EXIT") == 0)
        return INST_EXIT;

    if(strcmp(nombre, "MOV_IN") == 0)
        return INST_MOV_IN;

    if(strcmp(nombre, "MOV_OUT") == 0)
        return INST_MOV_OUT;

    if(strcmp(nombre, "COPY_MEM") == 0)
        return INST_COPY_MEM;

    if(strcmp(nombre, "MEM_ALLOC") == 0)
        return INST_MEM_ALLOC;

    if(strcmp(nombre, "MEM_FREE") == 0)
        return INST_MEM_FREE;

    return INST_DESCONOCIDA;
}


t_instruccion* decode(char* instruccion_raw) {

    t_instruccion* instruccion = malloc(sizeof(t_instruccion));

    instruccion->cantidad_parametros = 0;

    char* copia = strdup(instruccion_raw);

    char* token = strtok(copia, " ");

    instruccion->nombre = strdup(token);

    instruccion->tipo = obtener_tipo_instruccion(instruccion->nombre);

    while((token = strtok(NULL, " "))!= NULL && instruccion->cantidad_parametros < MAX_PARAMETROS) {

        instruccion->parametros[instruccion->cantidad_parametros] = strdup(token);

        instruccion->cantidad_parametros++;
    }

    free(copia);

    return instruccion;
}

