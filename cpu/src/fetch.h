#ifndef FETCH_H
#define FETCH_H

#include <stdint.h>

char* fetch(
    int socket_memoria,
    int pid,
    uint32_t pc
);

#endif