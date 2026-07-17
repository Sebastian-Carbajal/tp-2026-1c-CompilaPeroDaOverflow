#ifndef MEMORIA_USUARIO_H_
#define MEMORIA_USUARIO_H_

#include <stdint.h>
#include <stdbool.h>
#include <commons/collections/list.h>
#include <commons/log.h>

typedef struct {
    int id;
    uint32_t base;
    uint32_t tamanio;
} t_segmento;

typedef struct {
    uint32_t base;
    uint32_t tamanio;
} t_hueco;

typedef struct {
    int socket;
    uint32_t tamanio;
    uint32_t base_global;
    char* ip;
    char* puerto;
} t_memory_stick;

typedef enum {
    BEST_FIT,
    WORST_FIT
} t_estrategia;

void memoria_usuario_init(t_estrategia estrategia, t_log* log);
void agregar_memory_stick(int socket, uint32_t tamanio, char* ip, char* puerto);
bool obtener_info_stick(uint32_t direccion_fisica, char** ip, char** puerto, uint32_t* base, uint32_t* tamanio_stick);
uint32_t obtener_espacio_libre(void);

int crear_segmento(t_list* tabla_segmentos, int id, uint32_t tamanio);
void eliminar_segmento(t_list* tabla_segmentos, int id);
void liberar_todos_los_segmentos(t_list* tabla_segmentos);
void resetear_huecos_desde(uint32_t base_libre);

t_segmento* buscar_segmento(t_list* tabla_segmentos, int id);

bool hay_espacio_total(uint32_t tamanio);
bool hay_hueco_contiguo(uint32_t tamanio);

int stick_de_direccion(uint32_t direccion_fisica, uint32_t* offset_local);

t_list* obtener_memory_sticks(void);
void compactar_memoria(t_list* lista_procesos);

#endif
