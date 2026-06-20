#include "cpu_scheduler.h"
#include "../scheduler_main.h"

t_cpu_scheduler* crear_cpu(int id, int socket) {
    t_cpu_scheduler* cpu = malloc(sizeof(t_cpu_scheduler));
    cpu->id = id;
    cpu->socket = socket;
    cpu->socket_interrupt = -1;
    cpu->estado = CPU_LIBRE;
    return cpu;
}

// NOTA: estas dos asumen que quien las llama ya tiene mutex_cpus lockeado
t_cpu_scheduler* buscar_cpu_por_id(int id) {
    for (int i = 0; i < list_size(lista_cpus); i++) {
        t_cpu_scheduler* cpu = list_get(lista_cpus, i);
        if (cpu->id == id) return cpu;
    }
    return NULL;
}

t_cpu_scheduler* buscar_cpu_libre(void) {
    for (int i = 0; i < list_size(lista_cpus); i++) {
        t_cpu_scheduler* cpu = list_get(lista_cpus, i);
        if (cpu->estado == CPU_LIBRE) return cpu;
    }
    return NULL;
}

bool hay_cpu_libre(void) {
    pthread_mutex_lock(&mutex_cpus);
    bool resultado = (buscar_cpu_libre() != NULL);
    pthread_mutex_unlock(&mutex_cpus);
    return resultado;
}

void liberar_cpu(int id_cpu) {
    pthread_mutex_lock(&mutex_cpus);
    t_cpu_scheduler* cpu = buscar_cpu_por_id(id_cpu);
    if (cpu != NULL) {
        cpu->estado = CPU_LIBRE;
        log_info(logger_scheduler, "## CPU %d liberada", id_cpu);
    }
    pthread_mutex_unlock(&mutex_cpus);
    pthread_cond_signal(&cond_corto_plazo);
}