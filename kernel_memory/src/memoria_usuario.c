#include "memoria_usuario.h"
#include <stdlib.h>
#include <string.h>

static t_list* memory_sticks;
static t_list* huecos_libres;
static uint32_t tamanio_total;
static t_estrategia estrategia_actual;
static t_log* logger;

void memoria_usuario_init(t_estrategia estrategia, t_log* log) {
    memory_sticks = list_create();
    huecos_libres = list_create();
    tamanio_total = 0;
    estrategia_actual = estrategia;
    logger = log;
}

t_list* obtener_memory_sticks(void) {
    return memory_sticks;
}

// Agrega un hueco y lo fusiona con los huecos adyacentes si los hay.
// Sin este merge, liberar dos segmentos contiguos deja dos huecos chicos
// en vez de uno grande, y la memoria se fragmenta "falsamente".
static void agregar_hueco_libre(uint32_t base, uint32_t tamanio) {
    uint32_t nueva_base = base;
    uint32_t nuevo_tamanio = tamanio;

    // Buscar y absorber huecos adyacentes (antes y después)
    bool fusiono = true;
    while (fusiono) {
        fusiono = false;
        for (int i = 0; i < list_size(huecos_libres); i++) {
            t_hueco* h = list_get(huecos_libres, i);
            if (h->base + h->tamanio == nueva_base) {
                // hueco inmediatamente anterior
                nueva_base = h->base;
                nuevo_tamanio += h->tamanio;
                list_remove(huecos_libres, i);
                free(h);
                fusiono = true;
                break;
            }
            if (nueva_base + nuevo_tamanio == h->base) {
                // hueco inmediatamente posterior
                nuevo_tamanio += h->tamanio;
                list_remove(huecos_libres, i);
                free(h);
                fusiono = true;
                break;
            }
        }
    }

    t_hueco* nuevo = malloc(sizeof(t_hueco));
    nuevo->base = nueva_base;
    nuevo->tamanio = nuevo_tamanio;
    list_add(huecos_libres, nuevo);
}

void agregar_memory_stick(int socket, uint32_t tamanio, char* ip, char* puerto) {
    t_memory_stick* stick = malloc(sizeof(t_memory_stick));
    stick->socket = socket;
    stick->tamanio = tamanio;
    stick->base_global = tamanio_total;
    stick->ip = strdup(ip);
    stick->puerto = strdup(puerto);
    list_add(memory_sticks, stick);

    agregar_hueco_libre(tamanio_total, tamanio);

    tamanio_total += tamanio;
}

bool obtener_info_stick(uint32_t direccion_fisica, char** ip, char** puerto, uint32_t* base, uint32_t* tamanio_stick) {
    for (int i = 0; i < list_size(memory_sticks); i++) {
        t_memory_stick* stick = list_get(memory_sticks, i);
        uint32_t fin = stick->base_global + stick->tamanio;
        if (direccion_fisica >= stick->base_global && direccion_fisica < fin) {
            *ip = stick->ip;
            *puerto = stick->puerto;
            *base = stick->base_global;
            *tamanio_stick = stick->tamanio;
            return true;
        }
    }
    return false;
}

uint32_t obtener_espacio_libre(void) {
    uint32_t total = 0;
    for (int i = 0; i < list_size(huecos_libres); i++) {
        t_hueco* h = list_get(huecos_libres, i);
        total += h->tamanio;
    }
    return total;
}

bool hay_espacio_total(uint32_t tamanio) {
    return obtener_espacio_libre() >= tamanio;
}

bool hay_hueco_contiguo(uint32_t tamanio) {
    for (int i = 0; i < list_size(huecos_libres); i++) {
        t_hueco* h = list_get(huecos_libres, i);
        if (h->tamanio >= tamanio) return true;
    }
    return false;
}

static t_hueco* seleccionar_hueco(uint32_t tamanio) {
    t_hueco* elegido = NULL;
    for (int i = 0; i < list_size(huecos_libres); i++) {
        t_hueco* h = list_get(huecos_libres, i);
        if (h->tamanio < tamanio) continue;

        if (elegido == NULL) {
            elegido = h;
        } else if (estrategia_actual == BEST_FIT && h->tamanio < elegido->tamanio) {
            elegido = h;
        } else if (estrategia_actual == WORST_FIT && h->tamanio > elegido->tamanio) {
            elegido = h;
        }
    }
    return elegido;
}

static void consumir_hueco(t_hueco* hueco, uint32_t tamanio) {
    if (hueco->tamanio == tamanio) {
        list_remove_element(huecos_libres, hueco);
        free(hueco);
    } else {
        hueco->base += tamanio;
        hueco->tamanio -= tamanio;
    }
}

t_segmento* buscar_segmento(t_list* tabla_segmentos, int id) {
    for (int i = 0; i < list_size(tabla_segmentos); i++) {
        t_segmento* seg = list_get(tabla_segmentos, i);
        if (seg->id == id) return seg;
    }
    return NULL;
}

int crear_segmento(t_list* tabla_segmentos, int id, uint32_t tamanio) {
    t_hueco* hueco = seleccionar_hueco(tamanio);
    if (hueco == NULL) return -1;

    t_segmento* seg = malloc(sizeof(t_segmento));
    seg->id = id;
    seg->base = hueco->base;
    seg->tamanio = tamanio;
    list_add(tabla_segmentos, seg);

    consumir_hueco(hueco, tamanio);
    return 0;
}



// Reconstruye la lista de huecos dejando un único hueco desde 'base_libre'
// hasta el final de la memoria. Se usa después de compactar: todos los
// segmentos quedan contiguos al principio y lo demás es un solo hueco.
void resetear_huecos_desde(uint32_t base_libre) {
    list_clean_and_destroy_elements(huecos_libres, free);
    if (base_libre < tamanio_total) {
        t_hueco* h = malloc(sizeof(t_hueco));
        h->base = base_libre;
        h->tamanio = tamanio_total - base_libre;
        list_add(huecos_libres, h);
    }
}

void eliminar_segmento(t_list* tabla_segmentos, int id) {
    t_segmento* seg = buscar_segmento(tabla_segmentos, id);
    if (seg == NULL) return;

    agregar_hueco_libre(seg->base, seg->tamanio);
    list_remove_element(tabla_segmentos, seg);
    free(seg);
}

void liberar_todos_los_segmentos(t_list* tabla_segmentos) {
    while (list_size(tabla_segmentos) > 0) {
        t_segmento* seg = list_get(tabla_segmentos, 0);
        agregar_hueco_libre(seg->base, seg->tamanio);
        list_remove(tabla_segmentos, 0);
        free(seg);
    }
}

int stick_de_direccion(uint32_t direccion_fisica, uint32_t* offset_local) {
    for (int i = 0; i < list_size(memory_sticks); i++) {
        t_memory_stick* stick = list_get(memory_sticks, i);
        uint32_t fin = stick->base_global + stick->tamanio;
        if (direccion_fisica >= stick->base_global && direccion_fisica < fin) {
            *offset_local = direccion_fisica - stick->base_global;
            return stick->socket;
        }
    }
    return -1;
}

// Compactación: declarada acá pero implementada en el main porque necesita
// acceso a la estructura de procesos y a la comunicación con los sticks.
void compactar_memoria(t_list* lista_procesos) {
    (void)lista_procesos;
}
