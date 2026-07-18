#include "execute.h"
#include <string.h>
#include <stdlib.h>
#include "main.h"
#include "mmu.h"
#include "contexto.h"
#include <utils/protocolo.h>
#include <utils/serializacion.h>
#include <commons/collections/dictionary.h>
#include <commons/string.h>
#include <unistd.h>

t_dictionary* cache_sticks = NULL;

static int obtener_socket_stick(uint32_t dir_fisica, int socket_memoria, int id_cpu, uint32_t* out_offset, uint32_t* out_tam_stick) {
    if (cache_sticks == NULL) cache_sticks = dictionary_create();

    t_paquete* p_consulta = crear_paquete(OBTENER_INFO_STICK);
    agregar_a_paquete(p_consulta, &dir_fisica, sizeof(uint32_t));
    enviar_paquete(p_consulta, socket_memoria);
    eliminar_paquete(p_consulta);

    t_op_code op = recibir_operacion(socket_memoria); 
    if (op != RESPUESTA_OK) {
        log_error(logger, "KM no devolvió OK para OBTENER_INFO_STICK");
        return -1;
    }
    int size;
    void* buffer = recibir_buffer(&size, socket_memoria);
    if (buffer == NULL || size == 0) {
        log_error(logger, "Buffer vacío de KM para OBTENER_INFO_STICK");
        return -1;
    }
    
    int offset_buf = 0;
    int len_ip, len_puerto;
    uint32_t base_global = 0;
    uint32_t tam_stick = 0;
    
    memcpy(&len_ip, buffer + offset_buf, sizeof(int)); 
    offset_buf += sizeof(int);
    char* ip = malloc(len_ip);
    memcpy(ip, buffer + offset_buf, len_ip); 
    offset_buf += len_ip;
    
    memcpy(&len_puerto, buffer + offset_buf, sizeof(int)); 
    offset_buf += sizeof(int);
    char* puerto = malloc(len_puerto);
    memcpy(puerto, buffer + offset_buf, len_puerto); 
    offset_buf += len_puerto;
    
    memcpy(&base_global, buffer + offset_buf, sizeof(uint32_t));
    offset_buf += sizeof(uint32_t);

    memcpy(&tam_stick, buffer + offset_buf, sizeof(uint32_t));
    free(buffer);

    // Calculamos la direccion relativa para este Stick especifico
    *out_offset = dir_fisica - base_global;
    *out_tam_stick = tam_stick;

    char* key = string_from_format("%s:%s", ip, puerto);
    free(ip); 
    free(puerto);

    // Si ya lo conocemos, devolvemos el socket
    if (dictionary_has_key(cache_sticks, key)) {
        int socket_existente = (intptr_t) dictionary_get(cache_sticks, key);
        free(key);
        return socket_existente;
    }
    char** split = string_split(key, ":");
    int nuevo_socket = crear_conexion(split[0], split[1], logger); 
    string_array_destroy(split);

    if (nuevo_socket == -1) {
        log_error(logger, "Fallo al conectar al Stick en %s", key);
        free(key);
        return -1;
    }

    
    int mi_modulo = MODULO_CPU;
    send(nuevo_socket, &mi_modulo, sizeof(int), 0);
    
    
    int respuesta_ok;
    recv(nuevo_socket, &respuesta_ok, sizeof(int), MSG_WAITALL);
    
    
    send(nuevo_socket, &id_cpu, sizeof(int), 0);

    dictionary_put(cache_sticks, key, (void*)(intptr_t)nuevo_socket);

    return nuevo_socket;
}

void destruir_cache_sticks(t_dictionary* cache) {
    if (cache == NULL) return;

    // [FIX] No se cerraban los sockets de los sticks, se perdian N fds por cada proceso
    t_list* claves = dictionary_keys(cache);
    for (int i = 0; i < list_size(claves); i++) {
        char* key = list_get(claves, i);
        int socket_stick = (int)(intptr_t) dictionary_get(cache, key);
        if (socket_stick > 0) close(socket_stick);
    }
    list_destroy(claves);

    dictionary_destroy(cache);
}

static bool leer_memoria_fisica_cpu(uint32_t dir_fisica, uint32_t tamanio, void* buffer_destino, int socket_memoria, int id_cpu) {
    uint32_t leidos = 0;
    while (leidos < tamanio) {
        uint32_t offset_local = 0;
        uint32_t tam_stick = 0;
        int socket_stick = obtener_socket_stick(dir_fisica + leidos, socket_memoria, id_cpu, &offset_local, &tam_stick);
        
        if (socket_stick == -1) return false;

        uint32_t espacio_en_stick = tam_stick - offset_local;

        if (espacio_en_stick == 0) {
            log_error(logger, "CRÍTICO: espacio_en_stick es 0. Evitando bucle infinito.");
            return false;
        }

        uint32_t a_leer = tamanio - leidos;
        if (a_leer > espacio_en_stick) a_leer = espacio_en_stick; // Partimos la petición si no entra

        t_paquete* paquete = crear_paquete(STICK_LEER_BLOQUE);
        agregar_a_paquete(paquete, &offset_local, sizeof(uint32_t));
        agregar_a_paquete(paquete, &a_leer, sizeof(uint32_t));
        enviar_paquete(paquete, socket_stick);
        eliminar_paquete(paquete);

        t_op_code op = recibir_operacion(socket_stick);
        int size_lectura;
        void* buffer_lectura = recibir_buffer(&size_lectura, socket_stick);

        if (op == RESPUESTA_OK_STICK && buffer_lectura != NULL) {
            memcpy((char*)buffer_destino + leidos, buffer_lectura, a_leer);
        } else {
            if (buffer_lectura) free(buffer_lectura);
            return false;
        }
        
        free(buffer_lectura);
        leidos += a_leer;
    }
    return true;
}

static bool escribir_memoria_fisica_cpu(uint32_t dir_fisica, uint32_t tamanio, void* buffer_origen, int socket_memoria, int id_cpu) {
    uint32_t escritos = 0;
    while (escritos < tamanio) {
        uint32_t offset_local = 0;
        uint32_t tam_stick = 0;
        int socket_stick = obtener_socket_stick(dir_fisica + escritos, socket_memoria, id_cpu, &offset_local, &tam_stick);
        
        if (socket_stick == -1) return false;

        uint32_t espacio_en_stick = tam_stick - offset_local;

        if (espacio_en_stick == 0) {
            log_error(logger, "CRÍTICO: espacio_en_stick es 0. Evitando bucle infinito.");
            return false;
        }

        uint32_t a_escribir = tamanio - escritos;
        if (a_escribir > espacio_en_stick) a_escribir = espacio_en_stick; // Partimos la petición

        t_paquete* paquete = crear_paquete(STICK_ESCRIBIR_BLOQUE);
        agregar_a_paquete(paquete, &offset_local, sizeof(uint32_t));
        agregar_a_paquete(paquete, &a_escribir, sizeof(uint32_t));
        agregar_a_paquete(paquete, (char*)buffer_origen + escritos, a_escribir);
        enviar_paquete(paquete, socket_stick);
        eliminar_paquete(paquete);

        t_op_code op = recibir_operacion(socket_stick);
        int size_ok; 
        void* buf = recibir_buffer(&size_ok, socket_stick); 
        if (buf) free(buf);

        if (op != RESPUESTA_OK_STICK) return false;
        escritos += a_escribir;
    }
    return true;
}

static uint32_t leer_registro(t_registro_ref registro);
static void escribir_registro(t_registro_ref registro, uint32_t valor);
static bool es_syscall(char* nombre);

static void avisar_al_kernel(int socket_kernel, t_motivo_resultado_cpu motivo, int pid, int id_cpu) {
    int op = (int) motivo;
    enviar_datos(socket_kernel, &op, sizeof(int));
    enviar_datos(socket_kernel, &pid, sizeof(int));
    enviar_datos(socket_kernel, &id_cpu, sizeof(int));
}

static void preparar_syscall(int socket_memoria, int pid, t_registros* registros) {
    registros->PC++;
    t_contexto_ejecucion ctx;
    ctx.pid = pid;
    ctx.registros = *registros;
    ctx.tabla_segmentos = NULL;
    actualizar_contexto(socket_memoria, &ctx);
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

            string_trim(&instruccion->parametros[0]);
            t_registro_ref reg_destino = obtener_registro(registros, instruccion->parametros[0]);
            
            if (reg_destino.ptr == NULL) {
                log_error(logger, "Registro destino inválido: '%s'", instruccion->parametros[0]);
                return false;
            }

            t_registro_ref reg_si = obtener_registro(registros, "SI");
            uint32_t dir_logica = leer_registro(reg_si);
    
            uint32_t dir_fisica = 0;

            if (tabla_segmentos == NULL) {
                log_error(logger, "## PID: %d - Error: tabla_segmentos NULL", pid);
                return false;
            }

            if (traducir_direccion(tabla_segmentos, dir_logica, sizeof(uint32_t), &dir_fisica, tam_max_segmento) == -1) {
                log_error(logger, "## PID: %d - SEG_FAULT - Acceso fuera de segmento", pid);
                t_contexto_ejecucion ctx = { .pid = pid, .registros = *registros, .tabla_segmentos = NULL };
                actualizar_contexto(socket_memoria, &ctx);
                avisar_al_kernel(socket_kernel, SEG_FAULT, pid, id_cpu);
                return false;
            }
    
            uint32_t valor = 0;
            if (!leer_memoria_fisica_cpu(dir_fisica, sizeof(uint32_t), &valor, socket_memoria, id_cpu)) {
            log_error(logger, "Fallo lectura de Memory Stick.");
            return false;
            }

            escribir_registro(reg_destino, valor);
            log_info(logger, "PID: %d - Acción: LEER - Dirección Física: %u - Valor: %u", pid, dir_fisica, valor);
            return true;
        }   

        case INST_MOV_OUT: {
            
            t_registro_ref reg_di = obtener_registro(registros, "DI");
            uint32_t dir_logica = leer_registro(reg_di);
    
            uint32_t dir_fisica = 0;
            if (traducir_direccion(tabla_segmentos, dir_logica, sizeof(uint32_t), &dir_fisica, tam_max_segmento) == -1) {

                log_error(logger, "## PID: %d - SEG_FAULT - Acceso fuera de segmento", pid);
                t_contexto_ejecucion ctx = { .pid = pid, .registros = *registros, .tabla_segmentos = NULL };
                actualizar_contexto(socket_memoria, &ctx);
                avisar_al_kernel(socket_kernel, SEG_FAULT, pid, id_cpu);

                return false;
            }
            string_trim(&instruccion->parametros[0]);
            t_registro_ref reg_origen = obtener_registro(registros, instruccion->parametros[0]);
            
            if (reg_origen.ptr == NULL) {
                log_error(logger, "Registro origen inválido: '%s'", instruccion->parametros[0]);
                return false;
            }

            uint32_t valor = leer_registro(reg_origen);
            
            if (!escribir_memoria_fisica_cpu(dir_fisica, sizeof(uint32_t), &valor, socket_memoria, id_cpu)) {
            log_error(logger, "Fallo escritura en Memory Stick.");
            return false;
            }

            log_info(logger, "PID: %d - Acción: ESCRIBIR - Dirección Física: %u - Valor: %u", pid, dir_fisica, valor);
            return true;
        }

        case INST_COPY_MEM: {
            string_trim(&instruccion->parametros[2]);
            uint32_t dir_logica_origen = (uint32_t) strtol(instruccion->parametros[0], NULL, 10);
            uint32_t dir_logica_destino = (uint32_t) strtol(instruccion->parametros[1], NULL, 10);
            uint32_t tamaño = atoi(instruccion->parametros[2]);
    
            uint32_t dir_fisica_origen = 0;
            uint32_t dir_fisica_destino = 0;
    
            if (traducir_direccion(tabla_segmentos, dir_logica_origen, tamaño, &dir_fisica_origen, tam_max_segmento) == -1) {
                log_error(logger, "## PID: %d - SEG_FAULT - Acceso fuera de segmento (origen)", pid);
                t_contexto_ejecucion ctx = { .pid = pid, .registros = *registros, .tabla_segmentos = NULL };
                actualizar_contexto(socket_memoria, &ctx);
                avisar_al_kernel(socket_kernel, SEG_FAULT, pid, id_cpu);
                return false;
            }
    
            if (traducir_direccion(tabla_segmentos, dir_logica_destino, tamaño, &dir_fisica_destino, tam_max_segmento) == -1) {
                log_error(logger, "## PID: %d - SEG_FAULT - Acceso fuera de segmento (destino)", pid);

                t_contexto_ejecucion ctx = { .pid = pid, .registros = *registros, .tabla_segmentos = NULL };
                actualizar_contexto(socket_memoria, &ctx);
                avisar_al_kernel(socket_kernel, SEG_FAULT, pid, id_cpu);
                return false;
            }
    
           void* buffer_temporal = malloc(tamaño);
    
            if (!leer_memoria_fisica_cpu(dir_fisica_origen, tamaño, buffer_temporal, socket_memoria, id_cpu)) {
            free(buffer_temporal);
            return false;
            }

            if (!escribir_memoria_fisica_cpu(dir_fisica_destino, tamaño, buffer_temporal, socket_memoria, id_cpu)) {
            free(buffer_temporal);
            return false;
            }

            log_info(logger, "PID: %d - COPY_MEM: origen=%u, destino=%u, tamaño=%u", pid, dir_fisica_origen, dir_fisica_destino, tamaño);
            free(buffer_temporal);
            return true;
        }

        case INST_EXIT:{
            log_info(logger, "## PID: %d - EXIT", pid);
            // EXIT no incrementa PC utilmente, pero v1.1 pide actualizar contexto.
            registros->PC++;
            t_contexto_ejecucion ctx = { .pid = pid, .registros = *registros, .tabla_segmentos = NULL };
            actualizar_contexto(socket_memoria, &ctx);
            avisar_al_kernel(socket_kernel, EXIT, pid, id_cpu);

            if (cache_sticks != NULL) {
            destruir_cache_sticks(cache_sticks);
            cache_sticks = NULL; 
            }
            return false;
        }

        case INST_SLEEP: {
            log_info(logger, "## PID: %d - Syscall: SLEEP", pid);
            preparar_syscall(socket_memoria, pid, registros);
            avisar_al_kernel(socket_kernel, IO_SOLICITADA, pid, id_cpu);
            int tipo = IO_SLEEP;
            uint32_t tiempo = (uint32_t) strtol(instruccion->parametros[0], NULL, 10);
            enviar_datos(socket_kernel, &tipo, sizeof(int));
            enviar_datos(socket_kernel, &tiempo, sizeof(uint32_t));
            return false;
        }

        case INST_STDIN:
        case INST_STDOUT: {
            log_info(logger, "## PID: %d - Syscall: %s", pid, instruccion->nombre);

            // v1.1 (opción A): STDIN/STDOUT viajan al KS con DIRECCIÓN LÓGICA.
            // El KM traduce al momento de operar, con la tabla vigente, para que
            // una suspensión en vuelo (que reubica el segmento) no invalide la dir.
            // La CPU igual valida límites acá para cortar el SEG_FAULT temprano.
            t_registro_ref reg_dir = obtener_registro(registros, instruccion->parametros[0]);
            t_registro_ref reg_tam = obtener_registro(registros, instruccion->parametros[1]);
            uint32_t dir_logica = leer_registro(reg_dir);
            uint32_t tamanio = leer_registro(reg_tam);

            uint32_t dir_fisica_check = 0;
            if (traducir_direccion(tabla_segmentos, dir_logica, tamanio, &dir_fisica_check, tam_max_segmento) == -1) {
                log_error(logger, "## PID: %d - SEG_FAULT - Acceso fuera de segmento (IO)", pid);
                registros->PC++;
                t_contexto_ejecucion ctx = { .pid = pid, .registros = *registros, .tabla_segmentos = NULL };
                actualizar_contexto(socket_memoria, &ctx);
                avisar_al_kernel(socket_kernel, SEG_FAULT, pid, id_cpu);
                return false;
            }

            preparar_syscall(socket_memoria, pid, registros);
            avisar_al_kernel(socket_kernel, IO_SOLICITADA, pid, id_cpu);
            int tipo = (instruccion->tipo == INST_STDIN) ? IO_STDIN : IO_STDOUT;
            enviar_datos(socket_kernel, &tipo, sizeof(int));
            enviar_datos(socket_kernel, &dir_logica, sizeof(uint32_t));
            enviar_datos(socket_kernel, &tamanio, sizeof(uint32_t));
            return false;
        }
        case INST_MUTEX_CREATE:
        case INST_MUTEX_LOCK:
        case INST_MUTEX_UNLOCK: {
            log_info(logger, "## PID: %d - Syscall: %s", pid, instruccion->nombre);

            preparar_syscall(socket_memoria, pid, registros);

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
        
        case INST_MEM_ALLOC: {
            log_info(logger, "## PID: %d - Syscall: MEM_ALLOC", pid);
            preparar_syscall(socket_memoria, pid, registros);
            avisar_al_kernel(socket_kernel, MEM_ALLOC, pid, id_cpu);
            int id_seg = atoi(instruccion->parametros[0]);
            uint32_t tamanio = (uint32_t) strtol(instruccion->parametros[1], NULL, 10);
            enviar_datos(socket_kernel, &id_seg, sizeof(int));
            enviar_datos(socket_kernel, &tamanio, sizeof(uint32_t));
            return false;
        }

        case INST_MEM_FREE: {
            log_info(logger, "## PID: %d - Syscall: MEM_FREE", pid);
            preparar_syscall(socket_memoria, pid, registros);
            avisar_al_kernel(socket_kernel, MEM_FREE, pid, id_cpu);
            int id_seg = atoi(instruccion->parametros[0]);
            enviar_datos(socket_kernel, &id_seg, sizeof(int));
            return false;
        }

        case INST_INIT_PROC:{
            log_info(logger, "## PID: %d - Syscall: %s", pid, instruccion->nombre);
            preparar_syscall(socket_memoria, pid, registros);
            avisar_al_kernel(socket_kernel, INIT_PROC, pid, id_cpu);
            int prioridad = atoi(instruccion->parametros[1]);
            int len_path = strlen(instruccion->parametros[0]) + 1;
            enviar_datos(socket_kernel, &prioridad, sizeof(int));
            enviar_datos(socket_kernel, &len_path, sizeof(int));
            enviar_datos(socket_kernel, instruccion->parametros[0], len_path);

            int orden_del_scheduler = recibir_operacion(socket_kernel);
            if (orden_del_scheduler == CONTINUAR_EJECUCION_CPU) {
            return true; 
            }
            return false;
        }

        case INST_DESCONOCIDA:{
            log_error(logger, "Instruccion desconocida: %s", instruccion->nombre);
            return false;
        }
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
