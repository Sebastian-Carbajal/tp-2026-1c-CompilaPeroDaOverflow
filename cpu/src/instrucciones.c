#include <instrucciones.h>

t_contexto_ejecucion contexto;

    contexto.pid = recibir_pid(conexion_kernel);

    inicializar_registros(&contexto.registros);

    ciclo_instruccion(
        conexion_kernel_memoria,
        conexion_kernel,
        &contexto
    );