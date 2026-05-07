#include "conexion_con_cpu.h"
#include "../scheduler_main.h"
#include <utils/proceso.h>
#include "../planificadores/planificador_corto_plazo.h"
#include "../planificadores/planificador_largo_plazo.h"

void* atender_conexion_cpu(void* arg) {

    int socket_cliente = *(int*)arg;
    free(arg);

        log_info(logger_scheduler, "Hilo iniciado para atender a la CPU en el socket %d", socket_cliente);

    while (1) {

        // HAY QUE CREAR T_RESULTADO Y RECIBIR_RESULTADO_CPU 
        t_resultado resultado = recibir_resultado_cpu(socket_cliente);

        switch (resultado.motivo) {
            case INIT_PROC: { 
                //HAY QUE HACER CREAR PROCESO TODAVIA
                t_proceso* proceso = crear_proceso(resultado.path, resultado.prioridad);

                pthread_mutex_lock(&mutex_new);
                list_add(cola_new, proceso);
                pthread_mutex_unlock(&mutex_new);

                pthread_cond_signal(&cond_largo_plazo); // despierta largo plazo
                break;
            }

            case FIN_QUANTUM: { ... }
            case IO_SOLICITADA: { ... }
            case EXIT: { ... }
        }
    }
    return NULL;
}