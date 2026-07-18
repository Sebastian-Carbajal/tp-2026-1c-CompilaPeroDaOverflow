#ifndef PLANIFICADOR_MEDIANO_PLAZO_H
#define PLANIFICADOR_MEDIANO_PLAZO_H

#include <utils/proceso.h>
#include <stdbool.h>

// Timer de suspensión: si el proceso sigue en BLOCK tras SUSPENSION_TIMEOUT,
// se lo mueve a SUSP.BLOCK y se suspende su memoria en el KM.
void lanzar_timer_suspension(int pid, int id_bloqueo);

// Recorre los suspendidos por prioridad (y a igual prioridad, el que lleva
// más tiempo suspendido) y des-suspende los que entren sin compactar.
void intentar_desuspender_procesos(void);

// Envía la petición de IO al módulo correspondiente. Recibe un t_resultado*.
// Devuelve false si no hay modulo de ese tipo conectado. Usar el retorno para setear
// el flag ocupado, sino la cola queda trabada
bool enviar_peticion_a_io(void* resultado_ptr);

// BSOD: finaliza todos los Procesos y termina el scheduler.
void ejecutar_bsod(void);

#endif
