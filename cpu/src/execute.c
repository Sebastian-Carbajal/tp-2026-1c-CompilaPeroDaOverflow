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


bool execute(t_instruccion* instruccion, t_registros* registros, int socket_kernel, 
        int socket_memoria, int socket_memory_stick, int pid, uint32_t tam_max_segmento) {

    switch(instruccion->tipo) {
    
        case INST_NOOP:
            return true;
            

        case INST_SET:

            t_registro_ref reg =
                obtener_registro(
                    registros,
                    instruccion->parametros[0]
                );

            uint32_t valor =
                atoi(instruccion->parametros[1]);

            escribir_registro(reg, valor);

            return true;


        case INST_SUM:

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


        case INST_SUB:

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


        case INST_JNZ:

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


        case INST_MOV_IN: {
            
            t_registro_ref reg_destino = obtener_registro(registros, instruccion->parametros[0]);
            uint32_t dir_logica = atoi(instruccion->parametros[1]);
            
            
            uint32_t desplazamiento = obtener_desplazamiento(dir_logica, tam_max_segmento);
            if (!validar_acceso_segmento(desplazamiento, sizeof(uint32_t), tam_max_segmento)) {
                log_error(logger, "## PID: %d - SEG_FAULT - Acceso fuera de segmento", pid);
                return false;  
            }
            
            uint32_t dir_fisica = obtener_direccion_fisica(dir_logica, tam_max_segmento);
            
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
            
            uint32_t dir_logica = atoi(instruccion->parametros[0]);
            t_registro_ref reg_origen = obtener_registro(registros, instruccion->parametros[1]);
            
            uint32_t desplazamiento = obtener_desplazamiento(dir_logica, tam_max_segmento);

            if (!validar_acceso_segmento(desplazamiento, sizeof(uint32_t), tam_max_segmento)) {
                log_error(logger, "## PID: %d - SEG_FAULT - Acceso fuera de segmento", pid);
                return false; 
            }
            

            uint32_t dir_fisica = obtener_direccion_fisica(dir_logica, tam_max_segmento);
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
            
            uint32_t dir_logica_origen = atoi(instruccion->parametros[0]);
            uint32_t dir_logica_destino = atoi(instruccion->parametros[1]);
            uint32_t tamaño = atoi(instruccion->parametros[2]);
            
            uint32_t desplazamiento_origen = obtener_desplazamiento(dir_logica_origen, tam_max_segmento);
            uint32_t desplazamiento_destino = obtener_desplazamiento(dir_logica_destino, tam_max_segmento);
            
            if (!validar_acceso_segmento(desplazamiento_origen, tamaño, tam_max_segmento) ||
                !validar_acceso_segmento(desplazamiento_destino, tamaño, tam_max_segmento)) {
                log_error(logger, "## PID: %d - SEG_FAULT - Acceso fuera de segmento", pid);
                return false;  
            }
            
            uint32_t dir_fisica_origen = obtener_direccion_fisica(dir_logica_origen, tam_max_segmento);
            uint32_t dir_fisica_destino = obtener_direccion_fisica(dir_logica_destino, tam_max_segmento);
            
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


        case INST_EXIT:

            log_info(logger, "## PID: %d - EXIT", pid);

            return false;


        case INST_SLEEP:
        case INST_STDIN:
        case INST_STDOUT:
        case INST_MUTEX_CREATE:
        case INST_MUTEX_LOCK:
        case INST_MUTEX_UNLOCK:
        case INST_INIT_PROC:

            log_info(logger, "## PID: %d - Syscall: %s", pid, instruccion->nombre);

            return false;


        case INST_DESCONOCIDA:

            log_error(logger, "Instruccion desconocida: %s", instruccion->nombre);

            return false;
    }

    return false;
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