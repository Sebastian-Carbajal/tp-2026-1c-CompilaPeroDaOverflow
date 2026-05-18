#include "conexion_con_cpu.h"
#include "../scheduler_main.h"
#include <utils/proceso.h>
#include "../planificadores/planificador_corto_plazo.h"
#include "../planificadores/planificador_largo_plazo.h"


//SE ENCARGARIA DE LAS SYSCALLS Y FIN DE QUANTUM DE UN PROCESO
void* atender_conexion_cpu(void* arg) {

    int socket_cliente = *(int*)arg;
    free(arg);

        log_info(logger_scheduler, "Hilo iniciado para atender a la CPU en el socket %d", socket_cliente);

    while (1) {

        // HAY QUE CREAR T_RESULTADO Y RECIBIR_RESULTADO_CPU 
        t_resultado resultado = recibir_resultado_cpu(socket_cliente);

        if(resultado.motivo != FIN_QUANTUM) {
        log_info(logger_scheduler, "## (%d) - Solicitó syscall: %s", resultado.pid, motivo_a_string(resultado.motivo));
} else {
    log_info(logger_scheduler, "## (%d) - Desalojado por fin de quantum", resultado.pid);
    
}

        switch (resultado.motivo) {
            case INIT_PROC: { 
                
                t_proceso* proceso = crear_proceso(resultado.path, resultado.prioridad, logger_scheduler);

                pthread_mutex_lock(&mutex_new);
                list_add(cola_new, proceso);
                pthread_mutex_unlock(&mutex_new);

                pthread_cond_signal(&cond_largo_plazo); // despierta largo plazo
                break;
            }

            case FIN_QUANTUM: { 
                    pthread_mutex_lock(&mutex_exec);
                int pos = buscar_posicion(cola_exec, resultado.pid);
                
                if(pos == -1){
                    log_error(logger_scheduler, "## No se encontró el proceso con PID %d en EXEC", resultado.pid);
                    pthread_mutex_unlock(&mutex_exec);
                    break;
                }  

                t_proceso* proceso = list_remove(cola_exec, pos);
                pthread_mutex_unlock(&mutex_exec);

                log_info(logger_scheduler, "## (%d) - Desalojado por fin de quantum", proceso->pid);

                cambiar_estado(proceso, READY);

                pthread_mutex_lock(&mutex_ready);
                list_add(cola_ready, proceso);
                pthread_mutex_unlock(&mutex_ready);

                pthread_cond_signal(&cond_corto_plazo);
                break;

                //FALTA HACER QUE LA CPU ESTE LIBRE
                //SE PODRIA CREAR UN STRUCT CPU QUE TENGA UN ESTADO (LIBRE O NO) Y QUE EL SCHEDULER TENGA UNA LISTA DE CPUS
                //ENTONCES EN t_resultado_cpu SE MANDA EL ID DEL CPU, SE LE CAMBIA EL ESTADO
                // LA LISTA TAMBIEN SERVIRIA PARA PODER ASIGNAR LOS PROCESOS A LAS CPUS EN EL PLANIF CORTO PLAZO, HABRIA UNA FUNCION hay_cpu_libre
            }
            case IO_SOLICITADA: { ... }
            case EXIT: { ... }
        }
    }
    return NULL;
}