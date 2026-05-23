#ifndef CHECK_INTERRUPT_H
#define CHECK_INTERRUPT_H

#include <stdbool.h>

extern volatile bool hay_interrupcion;
extern int pid_interrumpido;

void* atender_interrupt(void* arg);

#endif