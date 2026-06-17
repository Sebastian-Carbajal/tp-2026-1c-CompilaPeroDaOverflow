#ifndef INSTRUCCIONES_H
#define INSTRUCCIONES_H

#define MAX_PARAMETROS 5

typedef enum {

    INST_NOOP,
    INST_SET,
    INST_SUM,
    INST_SUB,
    INST_JNZ,
    INST_SLEEP,
    INST_STDIN,
    INST_STDOUT,
    INST_MUTEX_CREATE,
    INST_MUTEX_LOCK,
    INST_MUTEX_UNLOCK,
    INST_INIT_PROC,
    INST_EXIT,
    INST_DESCONOCIDA,
    INST_MOV_IN,
    INST_MOV_OUT,
    INST_COPY_MEM,
    INST_MEM_ALLOC,
    INST_MEM_FREE

} t_tipo_instruccion;

typedef struct {

    t_tipo_instruccion tipo;

    char* nombre;

    char* parametros[MAX_PARAMETROS];

    int cantidad_parametros;

} t_instruccion;


void destruir_instruccion(
    t_instruccion* instruccion
);

#endif