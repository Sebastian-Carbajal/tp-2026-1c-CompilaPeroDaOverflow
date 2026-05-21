#ifndef INSTRUCCIONES_H
#define INSTRUCCIONES_H

#define MAX_PARAMETROS 5

typedef struct {

    char* nombre;

    char* parametros[MAX_PARAMETROS];

    int cantidad_parametros;

} t_instruccion;

t_instruccion* decode(
    char* instruccion_raw
);

void destruir_instruccion(
    t_instruccion* instruccion
);

#endif