#include "mutex_scheduler.h"
#include "scheduler_main.h"


void mutex_create(char* nombre){
    t_mutex* mutex_nuevo = malloc(sizeof(t_mutex));
    mutex_nuevo->nombre = nombre;
    mutex_nuevo->pid_tomador = -1 //EN -1 SIGNIFICA LIBRE, SI USARA OTRO NUMERO SE CONFUNDIRIA CON EL PID DEL PROCESO QUE LO TIENE
    mutex_nuevo->cola_espera = [];
}
