#ifndef EXECUTE_H
#define EXECUTE_H

#include "registros.h"
#include "instrucciones.h"

void execute(
    t_instruccion* instruccion,
    t_registros* registros
);

#endif