#include "execute.h"
#include <string.h>
#include <stdlib.h>
#include "main.h"
#include "mmu.h"
#include <utils/protocolo.h>
#include <utils/serializacion.h>

static uint32_t leer_registro(t_registro_ref registro);
static void escribir_registro(t_registro_ref registro, uint32_t valor);
static bool es_syscall(char* nombre);

static void avisar_al_kernel(int socket_kernel, t_motivo_resultado_cpu motivo, int pid, int id_cpu) {
    int op = (int) motivo;
    enviar_datos(socket_kernel, &op, sizeof(int));
    enviar_datos(socket_kernel, &pid, sizeof(int));
    enviar_datos(socket_kernel, &id_cpu, sizeof(int));
}

bool execute(t_instruccion* instruccion, t_registros* registros, int socket_kernel, 
        int socket_memoria, int socket_memory_stick, int pid, int id_cpu, uint32_t tam_max_segmento, t_list* tabla_segmentos) {

    switch(instruccion->tipo) {
    
        case INST_NOOP:
            return true;
            

        case INST_SET:{

            t_registro_ref reg =
                obtener_registro(
                    registros,
                    instruccion->parametros[0]
                );

            uint32_t valor =
                atoi(instruccion->parametros[1]);

            escribir_registro(reg, valor);

            return true;
    }

        case INST_SUM:{

            t_registro_ref destino =
                obtener_registro(
                    registros,
                    instruccion->parametros[0]
                );

            t_registro_ref origen =
                obtener_registro(
                    registros,
                    instruccion->parametros[1]
                );

            uint32_t resultado =
                leer_registro(destino) + leer_registro(origen);

            escribir_registro(destino, resultado);

            return true;
        }

        case INST_SUB:{

            t_registro_ref destino =
                obtener_registro(
                    registros,
                    instruccion->parametros[0]
                );

            t_registro_ref origen =
                obtener_registro(
                    registros,
                    instruccion->parametros[1]
                );

            uint32_t resultado =
                leer_registro(destino) - leer_registro(origen);

            escribir_registro(destino, resultado);

            return true;
        }

        case INST_JNZ:{

            t_registro_ref reg =
                obtener_registro(
                    registros,
                    instruccion->parametros[0]
                );

            if(leer_registro(reg) != 0) {

                registros->PC =
                    atoi(instruccion->parametros[1]);
            }

            return true;
        }

        case INST_MOV_IN: {
            if (tabla_segmentos == NULL) {
                log_error(logger, "## PID: %d - Error: tabla_segmentos NULL", pid);
                return false;
            }


            t_registro_ref reg_destino = obtener_registro(registros, instruccion->parametros[0]);
            uint32_t dir_logica = (uint32_t) strtol(instruccion->parametros[1], NULL, 10);
    
            uint32_t dir_fisica = 0;

            if (tabla_segmentos == NULL) {
                log_error(logger, "## PID: %d - Error: tabla_segmentos NULL", pid);
                return false;
            }

            if (traducir_direccion(tabla_segmentos, dir_logica, sizeof(uint32_t), &dir_fisica, tam_max_segmento) == -1) {
                log_error(logger, "## PID: %d - SEG_FAULT - Acceso fuera de segmento", pid);
                return false;
            }
    
            t_paquete* paquete = crear_paquete(PETICION_LECTURA_A_MEMORIA);
            agregar_a_paquete(paquete, &pid, sizeof(int));
            agregar_a_paquete(paquete, &dir_fisica, sizeof(uint32_t));
            uint32_t tamaño = sizeof(uint32_t);

            agregar_a_paquete(paquete, &tamaño, sizeof(uint32_t));
            enviar_paquete(paquete, socket_memoria);
            eliminar_paquete(paquete);
    
            uint32_t valor = 0;
            recibir_datos(socket_memoria, &valor, sizeof(uint32_t));
    
            escribir_registro(reg_destino, valor);
    
            log_info(logger, "PID: %d - Acción: LEER - Dirección Física: %u - Valor: %u", pid, dir_fisica, valor);
    
            return true;
        }   


        case INST_MOV_OUT: {
            
            uint32_t dir_logica = (uint32_t) strtol(instruccion->parametros[0], NULL, 10);
            t_registro_ref reg_origen = obtener_registro(registros, instruccion->parametros[1]);
    
            uint32_t dir_fisica = 0;
            if (traducir_direccion(tabla_segmentos, dir_logica, sizeof(uint32_t), &dir_fisica, tam_max_segmento) == -1) {

                log_error(logger, "## PID: %d - SEG_FAULT - Acceso fuera de segmento", pid);

                return false;
            }

            uint32_t valor = leer_registro(reg_origen);
            
            t_paquete* paquete = crear_paquete(PETICION_ESCRITURA_A_MEMORIA);
            agregar_a_paquete(paquete, &pid, sizeof(int));
            agregar_a_paquete(paquete, &dir_fisica, sizeof(uint32_t));
            uint32_t tamaño = sizeof(uint32_t);
            agregar_a_paquete(paquete, &tamaño, sizeof(uint32_t));
            agregar_a_paquete(paquete, &valor, sizeof(uint32_t));
            enviar_paquete(paquete, socket_memoria);
            eliminar_paquete(paquete);
            
            log_info(logger, "PID: %d - Acción: ESCRIBIR - Dirección Física: %u - Valor: %u", pid, dir_fisica, valor);
            
            return true;
        }

        case INST_COPY_MEM: {
            uint32_t dir_logica_origen = (uint32_t) strtol(instruccion->parametros[0], NULL, 10);
            uint32_t dir_logica_destino = (uint32_t) strtol(instruccion->parametros[1], NULL, 10);
            uint32_t tamaño = atoi(instruccion->parametros[2]);
    
            uint32_t dir_fisica_origen = 0;
            uint32_t dir_fisica_destino = 0;
    
            if (traducir_direccion(tabla_segmentos, dir_logica_origen, tamaño, &dir_fisica_origen, tam_max_segmento) == -1) {
                log_error(logger, "## PID: %d - SEG_FAULT - Acceso fuera de segmento (origen)", pid);
                return false;
            }
    
            if (traducir_direccion(tabla_segmentos, dir_logica_destino, tamaño, &dir_fisica_destino, tam_max_segmento) == -1) {
                log_error(logger, "## PID: %d - SEG_FAULT - Acceso fuera de segmento (destino)", pid);
                return false;
            }
    
            t_paquete* paquete_lectura = crear_paquete(PETICION_LECTURA_A_MEMORIA);
            agregar_a_paquete(paquete_lectura, &pid, sizeof(int));
            agregar_a_paquete(paquete_lectura, &dir_fisica_origen, sizeof(uint32_t));
            agregar_a_paquete(paquete_lectura, &tamaño, sizeof(uint32_t));
            enviar_paquete(paquete_lectura, socket_memoria);
            eliminar_paquete(paquete_lectura);
    
            void* buffer = malloc(tamaño);
            recibir_datos(socket_memoria, buffer, tamaño);
    
            t_paquete* paquete_escritura = crear_paquete(PETICION_ESCRITURA_A_MEMORIA);
            agregar_a_paquete(paquete_escritura, &pid, sizeof(int));
            agregar_a_paquete(paquete_escritura, &dir_fisica_destino, sizeof(uint32_t));

            agregar_a_paquete(paquete_escritura, &tamaño, sizeof(uint32_t));
            agregar_a_paquete(paquete_escritura, buffer, tamaño);
            enviar_paquete(paquete_escritura, socket_memoria);
            eliminar_paquete(paquete_escritura);
    
            log_info(logger, "PID: %d - COPY_MEM: origen=%u, destino=%u, tamaño=%u", pid, dir_fisica_origen, dir_fisica_destino, tamaño);
    
            free(buffer);
            return true;
        }


        case INST_EXIT:{

            log_info(logger, "## PID: %d - EXIT", pid);
            avisar_al_kernel(socket_kernel, EXIT, pid, id_cpu);

            return false;

        }

        case INST_SLEEP:
        case INST_STDIN:
        case INST_STDOUT:{
        log_info(logger, "## PID: %d - Syscall: %s", pid, instruccion->nombre);
            avisar_al_kernel(socket_kernel, IO_SOLICITADA, pid, id_cpu);

            return false;
        }
        case INST_MUTEX_CREATE:
        case INST_MUTEX_LOCK:
        case INST_MUTEX_UNLOCK: {
            log_info(logger, "## PID: %d - Syscall: %s", pid, instruccion->nombre);
            
            t_motivo_resultado_cpu motivo_mutex;
            if (instruccion->tipo == INST_MUTEX_CREATE) motivo_mutex = MUTEX_CREATE;
            else if (instruccion->tipo == INST_MUTEX_LOCK) motivo_mutex = MUTEX_LOCK;
            else motivo_mutex = MUTEX_UNLOCK;

            avisar_al_kernel(socket_kernel, motivo_mutex, pid, id_cpu);
            
            // Mandamos el string del parámetro (el nombre del mutex)
            int len_param = strlen(instruccion->parametros[0]) + 1;
            enviar_datos(socket_kernel, &len_param, sizeof(int));
            enviar_datos(socket_kernel, instruccion->parametros[0], len_param);
            
            return false;
        
        }
        
        case INST_INIT_PROC:{

            log_info(logger, "## PID: %d - Syscall: %s", pid, instruccion->nombre);
            avisar_al_kernel(socket_kernel, INIT_PROC, pid, id_cpu);

            return false;
        }


        case INST_DESCONOCIDA:{

            log_error(logger, "Instruccion desconocida: %s", instruccion->nombre);

            return false;
    }

    return false;
}
        }

static uint32_t leer_registro(t_registro_ref registro) {

    if(registro.tipo == REG_8)
        return *(uint8_t*) registro.ptr;

    return *(uint32_t*) registro.ptr;
}

static void escribir_registro(t_registro_ref registro, uint32_t valor) {

    if(registro.tipo == REG_8) {

        *(uint8_t*) registro.ptr = (uint8_t) valor;

        return;
    }

    *(uint32_t*) registro.ptr = valor;
}

static bool es_syscall(char* nombre) {

    return strcmp(nombre, "SLEEP") == 0
        || strcmp(nombre, "STDIN") == 0
        || strcmp(nombre, "STDOUT") == 0
        || strcmp(nombre, "MUTEX_CREATE") == 0
        || strcmp(nombre, "MUTEX_LOCK") == 0
        || strcmp(nombre, "MUTEX_UNLOCK") == 0
        || strcmp(nombre, "INIT_PROC") == 0
        || strcmp(nombre, "EXIT") == 0;
}
