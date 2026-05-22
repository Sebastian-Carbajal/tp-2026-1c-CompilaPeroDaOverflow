#include "instrucciones.h"
#include <stdlib.h>
#include <string.h>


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