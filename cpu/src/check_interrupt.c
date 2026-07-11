#include "check_interrupt.h"
#include "main.h"

#include <utils/protocolo.h>
#include <pthread.h>

volatile bool hay_interrupcion = false;
int pid_interrumpido = -1;

void* atender_interrupt(void* arg) {

    int socket_interrupt =*(int*) arg;

    while(1) {

        int pid =
            recibir_pid(socket_interrupt);

        // pid -1 = desalojo genérico (p.ej. por compactación): interrumpe
        // sea cual sea el proceso que esté ejecutando ahora.
        pid_interrumpido = pid;
        hay_interrupcion = true;

        log_info(logger, "## Interrupción recibida");
        if (pid != -1) log_info(logger, "## Interrupción para PID: %d", pid);
    }

    return NULL;
}