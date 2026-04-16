// ============================================================================
// CLIENTE DE PRUEBA - Simula conexiones al Kernel Memory
// ============================================================================
// Este programa NO es parte del TP. Es solo para probar que el servidor
// del Kernel Memory acepta conexiones y hace el handshake correctamente.
//
// Compilar:
//   gcc -g -Wall -o test_cliente test_cliente.c ../utils/src/utils/conexion.c -I../utils/src -lcommons -lpthread
//
// Ejecutar (con el kernel_memory ya corriendo):
//   ./test_cliente
// ============================================================================

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <utils/conexion.h>
#include <utils/protocolo.h>

// Función auxiliar que se conecta al servidor, hace el handshake
// con el tipo de módulo indicado, y reporta si fue exitoso.
void probar_conexion(char* ip, char* puerto, t_tipo_modulo tipo, char* nombre) {
    printf("\n--- Conectando como %s ---\n", nombre);

    // Crear logger temporal para esta prueba
    t_log* logger = log_create("test_cliente.log", "TEST", true, LOG_LEVEL_INFO);

    // Crear la conexión TCP al servidor del Kernel Memory
    int socket = crear_conexion(ip, puerto, logger);

    if (socket == -1) {
        printf("[FALLO] No se pudo conectar como %s\n", nombre);
        log_destroy(logger);
        return;
    }

    // Hacer el handshake: le decimos al servidor "soy una CPU" (o lo que sea)
    // y esperamos que nos responda con HANDSHAKE_OK
    int resultado = enviar_handshake(socket, tipo);

    if (resultado == 0) {
        printf("[OK] Handshake exitoso como %s (socket fd: %d)\n", nombre, socket);
    } else {
        printf("[FALLO] Handshake fallido como %s\n", nombre);
    }

    // Dejamos la conexión abierta un momento para que se vea en los logs
    // del servidor. En un módulo real, acá arrancaría el loop de trabajo.
    sleep(1);

    // Cerrar la conexión
    close(socket);
    printf("[INFO] Conexión de %s cerrada\n", nombre);

    log_destroy(logger);
}

int main() {
    char* ip = "127.0.0.1";    // localhost, porque estamos en la misma máquina
    char* puerto = "8002";      // el puerto que configuramos en kernel_memory.config

    printf("=== Test de conexiones al Kernel Memory ===\n");
    printf("Asegurate de que el Kernel Memory esté corriendo en el puerto %s\n", puerto);

    // Probamos conectar cada tipo de módulo, uno por uno.
    // Después de cada conexión esperamos 1 segundo para que los logs
    // del servidor sean claros y se vea cada conexión por separado.

    probar_conexion(ip, puerto, MODULO_KERNEL_SCHEDULER, "Kernel Scheduler");
    sleep(1);

    probar_conexion(ip, puerto, MODULO_CPU, "CPU 1");
    sleep(1);

    probar_conexion(ip, puerto, MODULO_CPU, "CPU 2");
    sleep(1);

    probar_conexion(ip, puerto, MODULO_MEMORY_STICK, "Memory Stick");
    sleep(1);

    probar_conexion(ip, puerto, MODULO_SWAP, "SWAP");

    printf("\n=== Test finalizado ===\n");
    printf("Revisá los logs del Kernel Memory para verificar que se registraron todas las conexiones.\n");

    return 0;
}
